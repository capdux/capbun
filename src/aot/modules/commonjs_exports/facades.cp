// Source: bun-v1.5.0 src/aot/modules/commonjs_exports/facades.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import load_proj from "../../load/project.cp";
import mod_interop from "../interop.cp";

pub const FileId = load_proj.FileId;
pub const ImportPhase = mod_interop.ImportPhase;
pub const ModuleKind = mod_interop.ModuleKind;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;

pub const Atom = u32;
pub const ExprId = u32;
pub const SymbolId = u32;
pub const SyntheticExportId = u32;
pub const ModuleFailureId = u32;
pub const NO_FACADE: u32 = 0xFFFF_FFFF;
pub const KNOWN_DEFAULT: Atom = 1;

pub struct Sym { file: FileId, id: SymbolId, }
pub union(enum) ModuleRef {
    File: FileId,
    Facade: FileId,
    Check: FileId,
    Other: void,
    fn eql(other: ModuleRef): bool { return std.meta.eql(_, other); }
}

pub enum KnownMarker: u8 { Present = 0, Absent = 1, }
pub enum Shape: u8 { Names = 0, Object = 1, Other = 2, }
pub enum ExportOrigin: u8 { Own = 0, Star = 1, }
pub union(enum) ExportBinding { Variable: Sym, Synthetic: SyntheticExportId, Other: void, }
pub struct ModuleExport { name: Atom, binding: ExportBinding, origin: ExportOrigin, is_read_from_object: bool, }
pub union(enum) SitePart { Specifier: void, Name: u32, Default: void, }
pub struct FailureOrder { site: u32, part: SitePart, }
pub struct CommonJsImport { importer: FileId, exporter: FileId, name: Atom, }
pub struct Facade {
    file: FileId,
    copies: std.array_list.Managed(SyntheticExportId),
    ranks: std.array_list.Managed(u32),
    exports: std.array_list.Managed(ModuleExport),
    captures: bool,
    static fn init(allocator: std.mem.Allocator, file: FileId): Facade {
        return Facade{
            file: file,
            copies: std.array_list.Managed(SyntheticExportId).init(allocator),
            ranks: std.array_list.Managed(u32).init(allocator),
            exports: std.array_list.Managed(ModuleExport).init(allocator),
            captures: false,
        };
    }
    ~init() {
        _.copies.deinit();
        _.ranks.deinit();
        _.exports.deinit();
    }
}

pub struct CheckedCopy { copy: SyntheticExportId, failure: ModuleFailureId, }
pub struct AbsentName { imported: CommonJsImport, order: FailureOrder, }
pub struct UnnumberedCheck { copy: SyntheticExportId, importer: FileId, order: FailureOrder, }
pub struct RequestedName { importer: FileId, exporter: FileId, owner: ModuleRef, name: Atom, }
pub struct RankedRequest { requested: RequestedName, site: u32, }

fn lessThanRankedRequest(ctx: void, a: RankedRequest, b: RankedRequest): bool {
    * = ctx;
    if (a.requested.importer != b.requested.importer) return a.requested.importer < b.requested.importer;
    return a.site < b.site;
}

pub struct ImportedName { exporter: FileId, owner: FileId, name: Atom, copy: SyntheticExportId, }
pub struct OwnerPlace { owner: FileId, place: u32, }

fn lessThanOwnerPlace(ctx: void, a: OwnerPlace, b: OwnerPlace): bool {
    * = ctx;
    if (a.owner != b.owner) return a.owner < b.owner;
    return a.place < b.place;
}

pub struct ExporterCopyKey { exporter: FileId, copy: SyntheticExportId, }
pub struct FileLink { importer: FileId, imported: FileId, }
pub struct PathEntry { file: FileId, next: usize, }
pub struct SeenNamespace {
    file: FileId,
    names: (std.array_list.Managed(Atom))?,
    ~init() {
        if (*n := _.names) { n.deinit(); }
    }
}

pub struct LinkedImportersEntry {
    root: FileId,
    importers: std.array_list.Managed(FileId),
    ~init() { _.importers.deinit(); }
}

pub struct UnnumberedChecksEntry {
    root: FileId,
    checks: std.array_list.Managed(UnnumberedCheck),
    ~init() { _.checks.deinit(); }
}

pub struct CheckedCopiesEntry {
    root: FileId,
    checks: std.array_list.Managed(CheckedCopy),
    ~init() { _.checks.deinit(); }
}

pub struct DecisionInputs {
    written_imports: std.array_list.Managed(CommonJsImport),
    names_read: std.array_list.Managed(RequestedName),
    imported_files: std.array_list.Managed(FileId),
    absent_names: std.array_list.Managed(AbsentName),
    linked_importers: std.array_list.Managed(LinkedImportersEntry),
    dropped_names: std.array_list.Managed(CommonJsImport),
    static fn init(allocator: std.mem.Allocator): DecisionInputs {
        return DecisionInputs{
            written_imports: std.array_list.Managed(CommonJsImport).init(allocator),
            names_read: std.array_list.Managed(RequestedName).init(allocator),
            imported_files: std.array_list.Managed(FileId).init(allocator),
            absent_names: std.array_list.Managed(AbsentName).init(allocator),
            linked_importers: std.array_list.Managed(LinkedImportersEntry).init(allocator),
            dropped_names: std.array_list.Managed(CommonJsImport).init(allocator),
        };
    }
    ~init() {
        _.written_imports.deinit();
        _.names_read.deinit();
        _.imported_files.deinit();
        _.absent_names.deinit();
        for (*li of _.linked_importers.items) { li.~init(); }
        _.linked_importers.deinit();
        _.dropped_names.deinit();
    }
}

pub struct SyntheticBindingRef { module: ModuleRef, name: Atom, }
pub union(enum) PendingBinding { Namespace: ModuleRef, Synthetic: SyntheticBindingRef, Other: void, }
pub struct AccessedMember { module: ModuleRef, request_kind: ModuleRequestKind, }
pub struct MemberAccessPair { member: ExprId, binding: PendingBinding, accessed: AccessedMember, }
pub struct JsxImportEntry { exporter: ModuleRef?, export_name_atom: Atom, binding: PendingBinding, }
pub struct FileImportsView {
    bindings: []const PendingBinding,
    namespace_values: []const ModuleRef,
    mocked_modules: []const ModuleRef,
    members: []const MemberAccessPair,
    jsx: []const JsxImportEntry,
}

pub struct RequestDraftView { target: ModuleRef, phase: ImportPhase, }
pub struct FileScanView { kind: ModuleKind, requests: []const RequestDraftView, }
pub struct OwnerName { owner: ModuleRef, name: Atom, }
pub union(enum) ExportTarget { Binding: Sym, Nothing: void, Name: OwnerName, }
pub struct CommonJsExportsView {
    ctx: *!?,
    has_text_fn: *const fn (*!?, ModuleRef): bool,
    text_has_names_fn: *const fn (*!?, ModuleRef): bool,
    text_is_half_fn: *const fn (*!?, ModuleRef): bool,
    text_always_found_fn: *const fn (*!?, ModuleRef, Atom): bool,
    has_names_fn: *const fn (*!?, ModuleRef): bool,
    marker_for_imports_fn: *const fn (*!?, ModuleRef): KnownMarker?,
    has_default_of_its_own_fn: *const fn (*!?, ModuleRef): bool,
    owner_of_fn: *const fn (*!?, ModuleRef, Atom): OwnerName?,
    synthetic_id_fn: *const fn (*!?, ModuleRef, Atom): SyntheticExportId?,
    is_import_bound_to_variable_fn: *const fn (*!?, ModuleRef, Atom): bool,
    imported_target_fn: *const fn (*!?, ModuleRef, Atom): ExportTarget,
    shape_fn: *const fn (*!?, ModuleRef): Shape,
    marker_fn: *const fn (*!?, ModuleRef): KnownMarker?,
    has_getter_for_unknown_name_fn: *const fn (*!?, ModuleRef): bool,
}

pub struct FacadeBuildView {
    ctx: *!?,
    file_count: usize,
    compiled_files: []const FileId,
    commonjs_namespace_loads: []const FileId,
    commonjs_imports: []const CommonJsImport,
    dropped_commonjs_names: []const CommonJsImport,
    absent_commonjs_names: []const AbsentName,
    find_commonjs_file_fn: *const fn (*!?, ModuleRef): FileId?,
    find_scan_fn: *const fn (*!?, FileId): FileScanView?,
    find_commonjs_exporter_fn: *const fn (*!?, ModuleRef, Atom): FileId?,
    member_key_name_fn: *const fn (*!?, FileId, ExprId): Atom?,
    commonjs_names_of_fn: *const fn (*!?, std.mem.Allocator, ModuleRef): ((std.array_list.Managed(Atom))?)!std.mem.Allocator.Error,
    compare_atoms_fn: *const fn (*!?, Atom, Atom): std.math.Order,
    is_prefix_root_fn: *const fn (*!?, FileId): bool,
}

fn lessThanFileId(ctx: void, a: FileId, b: FileId): bool {
    * = ctx;
    return a < b;
}

fn lessThanU32(ctx: void, a: u32, b: u32): bool {
    * = ctx;
    return a < b;
}

fn sortAndDedupFiles(list: *std.array_list.Managed(FileId)) {
    const empty_ctx: void = undefined;
    std.sort.pdq(FileId, list.items, empty_ctx, lessThanFileId);
    let write_idx: usize = 0;
    for (v of list.items) {
        if (write_idx == 0 || list.items[write_idx - 1] != v) {
            list.items[write_idx] = v;
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn sortAndDedupU32(list: *std.array_list.Managed(u32)) {
    const empty_ctx: void = undefined;
    std.sort.pdq(u32, list.items, empty_ctx, lessThanU32);
    let write_idx: usize = 0;
    for (v of list.items) {
        if (write_idx == 0 || list.items[write_idx - 1] != v) {
            list.items[write_idx] = v;
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

pub fn collectSeenNamespaces(allocator: std.mem.Allocator, view: *const FacadeBuildView, imports: []const FileImportsView): (std.array_list.Managed(FileId))! {
    let seen = std.array_list.Managed(FileId).init(allocator);
    errdefer seen.deinit();
    seen.appendSlice(view.commonjs_namespace_loads)?;
    for (fi of imports) {
        for (b of fi.bindings) {
            switch (b) {
                .Namespace mod => {
                    if (cjs := view.find_commonjs_file_fn(view.ctx, mod)) {
                        for (nv of fi.namespace_values) {
                            if (nv.eql(ModuleRef{ File: cjs })) {
                                seen.append(cjs)?;
                                break;
                            }
                        }
                    }
                },
                .Synthetic, .Other => {},
            }
        }
        for (mod of fi.mocked_modules) {
            if (cjs := view.find_commonjs_file_fn(view.ctx, mod)) { seen.append(cjs)?; }
        }
    }
    sortAndDedupFiles(&seen);
    return move seen;
}

fn findEsModule(view: *const FacadeBuildView, file: FileId): FileScanView? {
    const scan = (view.find_scan_fn(view.ctx, file)) ?? return null;
    if (scan.kind == .SourceText) return scan;
    return null;
}

pub fn collectImportedFiles(allocator: std.mem.Allocator, view: *const FacadeBuildView): (std.array_list.Managed(FileId))! {
    let imported = std.array_list.Managed(FileId).init(allocator);
    errdefer imported.deinit();
    for (importer of view.compiled_files) {
        const scan = (findEsModule(view, importer)) ?? continue;
        for (req of scan.requests) {
            if (req.phase == .Evaluation) {
                if (cjs := view.find_commonjs_file_fn(view.ctx, req.target)) { imported.append(cjs)?; }
            }
        }
    }
    sortAndDedupFiles(&imported);
    return move imported;
}

pub fn collectNamesRead(allocator: std.mem.Allocator, view: *const FacadeBuildView, imports: []const FileImportsView): (std.array_list.Managed(RequestedName))! {
    let names = std.array_list.Managed(RequestedName).init(allocator);
    errdefer names.deinit();
    const count = if (view.compiled_files.len < imports.len) view.compiled_files.len else imports.len;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const importer = view.compiled_files[i];
        const fi = &imports[i];
        for (m of fi.members) {
            if (m.accessed.request_kind == .Import) {
                if (wname := view.member_key_name_fn(view.ctx, importer, m.member)) {
                    switch (m.binding) {
                        .Synthetic syn => {
                            if (exporter := view.find_commonjs_exporter_fn(view.ctx, m.accessed.module, wname)) {
                                names.append(RequestedName{ importer: importer, exporter: exporter, owner: syn.module, name: syn.name, })?;
                            }
                        },
                        .Namespace, .Other => {},
                    }
                }
            }
        }
        for (jsx of fi.jsx) {
            if (named_mod := jsx.exporter) {
                switch (jsx.binding) {
                    .Synthetic syn => {
                        if (exporter := view.find_commonjs_exporter_fn(view.ctx, named_mod, jsx.export_name_atom)) {
                            names.append(RequestedName{ importer: importer, exporter: exporter, owner: syn.module, name: syn.name, })?;
                        }
                    },
                    .Namespace, .Other => {},
                }
            }
        }
    }
    return move names;
}

pub fn collectImportsBetweenEsModules(allocator: std.mem.Allocator, view: *const FacadeBuildView): (std.array_list.Managed(FileLink))! {
    let imports = std.array_list.Managed(FileLink).init(allocator);
    errdefer imports.deinit();
    for (importer of view.compiled_files) {
        const scan = (findEsModule(view, importer)) ?? continue;
        for (req of scan.requests) {
            switch (req.target) {
                .File target => {
                    if (findEsModule(view, target) != null) {
                        imports.append(FileLink{ importer: importer, imported: target })?;
                    }
                },
                .Facade, .Check, .Other => {},
            }
        }
    }
    return move imports;
}

fn sumCounts(counts: []u32) {
    let i: usize = 1;
    while (i < counts.len) : (i += 1) { counts[i] += counts[i - 1]; }
}

pub fn findModulesThatLeadTo(allocator: std.mem.Allocator, targets: []const FileId, imports: []const FileLink, file_count: usize): (std.array_list.Managed(bool))! {
    let ends = std.array_list.Managed(u32).init(allocator);
    defer ends.deinit();
    ends.appendNTimes(0, file_count + 1)?;
    for (link of imports) { ends.items[(link.imported as usize) + 1] += 1; }
    sumCounts(ends.items);
    let importers = std.array_list.Managed(FileId).init(allocator);
    defer importers.deinit();
    importers.appendNTimes(0, imports.len)?;
    for (link of imports) {
        const idx = link.imported as usize;
        const place = ends.items[idx] as usize;
        importers.items[place] = link.importer;
        ends.items[idx] += 1;
    }
    let leads_there = std.array_list.Managed(bool).init(allocator);
    errdefer leads_there.deinit();
    leads_there.appendNTimes(false, file_count)?;
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    pending.appendSlice(targets)?;
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        const idx = file as usize;
        if (leads_there.items[idx]) continue;
        leads_there.items[idx] = true;
        const first: usize = if (idx == 0) 0 else (ends.items[idx - 1] as usize);
        const last: usize = ends.items[idx] as usize;
        pending.appendSlice(importers.items[first..last])?;
    }
    return move leads_there;
}

pub fn listImportersInLinkOrder(
    allocator: std.mem.Allocator,
    root: FileId,
    imports: []const FileLink,
    first_imports: []const u32,
    is_importer: []const bool,
): (std.array_list.Managed(FileId))! {
    let order = std.array_list.Managed(FileId).init(allocator);
    errdefer order.deinit();
    let is_visited = std.array_list.Managed(bool).init(allocator);
    defer is_visited.deinit();
    is_visited.appendNTimes(false, is_importer.len)?;
    is_visited.items[root as usize] = true;
    let path = std.array_list.Managed(PathEntry).init(allocator);
    defer path.deinit();
    let file = root;
    let next: usize = first_imports[root as usize] as usize;
    while (true) {
        if (next < imports.len && imports[next].importer == file) {
            const imported = imports[next].imported;
            next += 1;
            if (!is_visited.items[imported as usize]) {
                is_visited.items[imported as usize] = true;
                path.append(PathEntry{ file: file, next: next })?;
                file = imported;
                next = first_imports[imported as usize] as usize;
            }
        } else {
            if (is_importer[file as usize]) { order.append(file)?; }
            if (path.items.len == 0) break;
            const outer = path.pop().?;
            file = outer.file;
            next = outer.next;
        }
    }
    return move order;
}

fn findNamesToCheck(allocator: std.mem.Allocator, inputs: *DecisionInputs, view: *const FacadeBuildView)! {
    if (view.absent_commonjs_names.len == 0) return;
    inputs.absent_names.appendSlice(view.absent_commonjs_names)?;
    const file_count = view.file_count;
    let importers = std.array_list.Managed(FileId).init(allocator);
    defer importers.deinit();
    let is_importer = std.array_list.Managed(bool).init(allocator);
    defer is_importer.deinit();
    is_importer.appendNTimes(false, file_count)?;
    for (ab of inputs.absent_names.items) {
        importers.append(ab.imported.importer)?;
        is_importer.items[ab.imported.importer as usize] = true;
    }
    let links = collectImportsBetweenEsModules(allocator, view)?;
    defer links.deinit();
    let leads = findModulesThatLeadTo(allocator, importers.items, links.items, file_count)?;
    defer leads.deinit();
    let write_idx: usize = 0;
    for (lnk of links.items) {
        if (leads.items[lnk.imported as usize]) {
            links.items[write_idx] = lnk;
            write_idx += 1;
        }
    }
    links.items.len = write_idx;
    let first_links = std.array_list.Managed(u32).init(allocator);
    defer first_links.deinit();
    first_links.appendNTimes(0, file_count + 1)?;
    for (lnk of links.items) { first_links.items[(lnk.importer as usize) + 1] += 1; }
    sumCounts(first_links.items);
    for (root of view.compiled_files) {
        if (leads.items[root as usize] && view.is_prefix_root_fn(view.ctx, root)) {
            let linked = listImportersInLinkOrder(allocator, root, links.items, first_links.items, is_importer.items)?;
            inputs.linked_importers.append(LinkedImportersEntry{ root: root, importers: move linked })?;
        }
    }
}

pub fn isKnownOnlyAtRunTime(exports: *const CommonJsExportsView, owner: ModuleRef, name: Atom): bool {
    if (!exports.has_text_fn(exports.ctx, owner)) return false;
    if (exports.has_names_fn(exports.ctx, owner)) return false;
    if (!exports.text_has_names_fn(exports.ctx, owner) || exports.text_is_half_fn(exports.ctx, owner)) { return true; }
    if (name == KNOWN_DEFAULT) {
        const marker = exports.marker_for_imports_fn(exports.ctx, owner);
        const is_absent = marker != null && marker.? == .Absent;
        return !is_absent && !exports.has_default_of_its_own_fn(exports.ctx, owner);
    }
    return !exports.text_always_found_fn(exports.ctx, owner, name);
}

fn sortAtoms(items: []Atom, view: *const FacadeBuildView) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && view.compare_atoms_fn(view.ctx, key, items[j - 1]) == .lt) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}

pub struct Facades {
    allocator: std.mem.Allocator,
    inputs: DecisionInputs,
    imported_names: std.array_list.Managed(ImportedName),
    places_by_owner: std.array_list.Managed(OwnerPlace),
    seen_namespaces: std.array_list.Managed(SeenNamespace),
    copies_that_stay_empty: std.array_list.Managed(SyntheticExportId),
    facade_indices: std.array_list.Managed(u32),
    facades: std.array_list.Managed(Facade),
    unnumbered_checks: std.array_list.Managed(UnnumberedChecksEntry),
    checks: std.array_list.Managed(CheckedCopiesEntry),
    static fn initEmpty(allocator: std.mem.Allocator, file_count: usize): Facades! {
        let indices = std.array_list.Managed(u32).init(allocator);
        errdefer indices.deinit();
        indices.appendNTimes(NO_FACADE, file_count)?;
        return Facades{
            allocator: allocator,
            inputs: DecisionInputs.init(allocator),
            imported_names: std.array_list.Managed(ImportedName).init(allocator),
            places_by_owner: std.array_list.Managed(OwnerPlace).init(allocator),
            seen_namespaces: std.array_list.Managed(SeenNamespace).init(allocator),
            copies_that_stay_empty: std.array_list.Managed(SyntheticExportId).init(allocator),
            facade_indices: move indices,
            facades: std.array_list.Managed(Facade).init(allocator),
            unnumbered_checks: std.array_list.Managed(UnnumberedChecksEntry).init(allocator),
            checks: std.array_list.Managed(CheckedCopiesEntry).init(allocator),
        };
    }
    static fn build(allocator: std.mem.Allocator, view: *const FacadeBuildView, imports: []const FileImportsView): Facades! {
        let out = Facades.initEmpty(allocator, view.file_count)?;
        errdefer out.~init();
        let seen = collectSeenNamespaces(allocator, view, imports)?;
        defer seen.deinit();
        for (file of seen.items) {
            let names_opt = view.commonjs_names_of_fn(view.ctx, allocator, ModuleRef{ File: file })?;
            if (*ns := names_opt) { sortAtoms(ns.items, view); }
            out.seen_namespaces.append(SeenNamespace{ file: file, names: move names_opt })?;
        }
        out.inputs.written_imports.appendSlice(view.commonjs_imports)?;
        let names_read = collectNamesRead(allocator, view, imports)?;
        out.inputs.names_read.deinit();
        out.inputs.names_read = move names_read;
        let imp_files = collectImportedFiles(allocator, view)?;
        out.inputs.imported_files.deinit();
        out.inputs.imported_files = move imp_files;
        out.inputs.dropped_names.appendSlice(view.dropped_commonjs_names)?;
        findNamesToCheck(allocator, &out.inputs, view)?;
        return move out;
    }
    ~init() {
        _.inputs.~init();
        _.imported_names.deinit();
        _.places_by_owner.deinit();
        for (*sn of _.seen_namespaces.items) { sn.~init(); }
        _.seen_namespaces.deinit();
        _.copies_that_stay_empty.deinit();
        _.facade_indices.deinit();
        for (*f of _.facades.items) { f.~init(); }
        _.facades.deinit();
        for (*uc of _.unnumbered_checks.items) { uc.~init(); }
        _.unnumbered_checks.deinit();
        for (*cc of _.checks.items) { cc.~init(); }
        _.checks.deinit();
    }
    fn findIndex(file: FileId): usize? {
        if ((file as usize) >= _.facade_indices.items.len) return null;
        const place = _.facade_indices.items[file as usize];
        if (place == NO_FACADE || (place as usize) >= _.facades.items.len) return null;
        return place as usize;
    }
    fn ensureFacadeIndex(*_, file: FileId): usize! {
        const idx = file as usize;
        let place = _.facade_indices.items[idx];
        if (place == NO_FACADE) {
            place = _.facades.items.len as u32;
            _.facade_indices.items[idx] = place;
            _.facades.append(Facade.init(_.allocator, file))?;
        }
        return place as usize;
    }
    fn findSeenNamespacePos(file: FileId): usize {
        let lo: usize = 0;
        let hi: usize = _.seen_namespaces.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.seen_namespaces.items[mid].file < file) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return lo;
    }
    fn addCopy(*_, exporter: FileId, owner: FileId, copy: SyntheticExportId, rank: u32)! {
        const fidx = _.ensureFacadeIndex(exporter)?;
        let already = false;
        for (c of _.facades.items[fidx].copies.items) {
            if (c == copy) {
                already = true;
                break;
            }
        }
        if (!already) {
            const ranks = _.facades.items[fidx].ranks.items;
            let lo: usize = 0;
            let hi: usize = ranks.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (ranks[mid] < rank) {
                    lo = mid + 1;
                } else { hi = mid; }
            }
            _.facades.items[fidx].copies.insert(lo, copy)?;
            _.facades.items[fidx].ranks.insert(lo, rank)?;
        }
        * = _.ensureFacadeIndex(owner)?;
    }
    fn listImportedNames(*_, exports: *const CommonJsExportsView, written: []const CommonJsImport, read: []const RequestedName)! {
        let requested = std.array_list.Managed(RankedRequest).init(_.allocator);
        defer requested.deinit();
        let site: u32 = 0;
        for (imp of written) {
            if (on := exports.owner_of_fn(exports.ctx, ModuleRef{ File: imp.exporter }, imp.name)) {
                requested.append(RankedRequest{
                    requested: RequestedName{
                        importer: imp.importer,
                        exporter: imp.exporter,
                        owner: on.owner,
                        name: on.name,
                    },
                    site: site,
                })?;
                site += 1;
            }
        }
        for (r of read) {
            requested.append(RankedRequest{ requested: r, site: site })?;
            site += 1;
        }
        const empty_ctx: void = undefined;
        std.sort.pdq(RankedRequest, requested.items, empty_ctx, lessThanRankedRequest);
        let listed = std.AutoHashMap(ExporterCopyKey, void).init(_.allocator);
        defer listed.deinit();
        _.imported_names.items.len = 0;
        for (item of requested.items) {
            const req = item.requested;
            const owner_file: FileId = switch (req.owner) { .File f => f, .Facade, .Check, .Other => continue, };
            const copy = (exports.synthetic_id_fn(exports.ctx, req.owner, req.name)) ?? continue;
            const key = ExporterCopyKey{ exporter: req.exporter, copy: copy };
            if (!listed.contains(key)) {
                listed.put(key, {})?;
                _.imported_names.append(ImportedName{ exporter: req.exporter, owner: owner_file, name: req.name, copy: copy, })?;
            }
        }
        _.places_by_owner.items.len = 0;
        let pos: u32 = 0;
        for (imp of _.imported_names.items) {
            _.places_by_owner.append(OwnerPlace{ owner: imp.owner, place: pos })?;
            pos += 1;
        }
        std.sort.pdq(OwnerPlace, _.places_by_owner.items, empty_ctx, lessThanOwnerPlace);
    }
    fn addImportedName(*_, exports: *const CommonJsExportsView, place: u32)! {
        const item = _.imported_names.items[place as usize];
        const module = ModuleRef{ File: item.owner };
        if (exports.is_import_bound_to_variable_fn(exports.ctx, module, item.name)) return;
        _.addCopy(item.exporter, item.owner, item.copy, place)?;
        if (isKnownOnlyAtRunTime(exports, module, item.name)) {
            const fidx = _.ensureFacadeIndex(item.owner)?;
            _.facades.items[fidx].captures = true;
        }
    }
    fn exportOf(*_, exports: *const CommonJsExportsView, file: FileId, name: Atom, rank: u32): (ModuleExport?)! {
        const binding: ExportBinding = switch (exports.imported_target_fn(exports.ctx, ModuleRef{ File: file }, name)) {
            .Binding sym => ExportBinding{ Variable: sym },
            .Nothing => return null,
            .Name on => {
                const copy = (exports.synthetic_id_fn(exports.ctx, on.owner, on.name)) ?? return null;
                switch (on.owner) {
                    .File owner_file => {
                        if (!exports.is_import_bound_to_variable_fn(exports.ctx, on.owner, on.name)) {
                            _.addCopy(file, owner_file, copy, rank)?;
                        }
                    },
                    .Facade, .Check, .Other => {},
                }
                ExportBinding{ Synthetic: copy }
            },
        };
        return ModuleExport{ name: name, binding: binding, origin: .Own, is_read_from_object: true, };
    }
    fn addSeenNamespace(*_, exports: *const CommonJsExportsView, place: usize)! {
        const file = _.seen_namespaces.items[place].file;
        const module = ModuleRef{ File: file };
        const is_said_by_text = exports.shape_fn(exports.ctx, module) == .Names && exports.marker_fn(exports.ctx, module) != null;
        const first_rank: u32 = _.imported_names.items.len as u32;
        if (is_said_by_text && _.seen_namespaces.items[place].names != null) {
            let table = std.array_list.Managed(ModuleExport).init(_.allocator);
            errdefer table.deinit();
            const nlen = _.seen_namespaces.items[place].names.?.items.len;
            let ni: usize = 0;
            while (ni < nlen) : (ni += 1) {
                const nm = _.seen_namespaces.items[place].names.?.items[ni];
                if (exp := _.exportOf(exports, file, nm, first_rank + (ni as u32))?) { table.append(exp)?; }
            }
            const fidx = _.ensureFacadeIndex(file)?;
            _.facades.items[fidx].exports.deinit();
            _.facades.items[fidx].exports = move table;
        } else {
            const fidx = _.ensureFacadeIndex(file)?;
            _.facades.items[fidx].captures = true;
            _.facades.items[fidx].exports.items.len = 0;
        }
    }
    fn addImportedFile(*_, exports: *const CommonJsExportsView, file: FileId)! {
        const mod = ModuleRef{ File: file };
        const needs_capture = !exports.has_text_fn(exports.ctx, mod)
            || !exports.text_has_names_fn(exports.ctx, mod)
            || exports.has_getter_for_unknown_name_fn(exports.ctx, mod);
        if (needs_capture) {
            const fidx = _.ensureFacadeIndex(file)?;
            _.facades.items[fidx].captures = true;
        }
    }
    fn decideChecks(
        *_,
        exports: *const CommonJsExportsView,
        absent_names: []const AbsentName,
        linked_importers: []const LinkedImportersEntry,
        dropped_names: []const CommonJsImport,
    )! {
        for (entry of linked_importers) {
            let checks = std.array_list.Managed(UnnumberedCheck).init(_.allocator);
            errdefer checks.deinit();
            for (importer of entry.importers.items) {
                let lo: usize = 0;
                let hi: usize = absent_names.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (absent_names[mid].imported.importer < importer) {
                        lo = mid + 1;
                    } else { hi = mid; }
                }
                let k = lo;
                while (k < absent_names.len && absent_names[k].imported.importer == importer) : (k += 1) {
                    const ab = absent_names[k];
                    if (on := exports.owner_of_fn(exports.ctx, ModuleRef{ File: ab.imported.exporter }, ab.imported.name)) {
                        if (copy := exports.synthetic_id_fn(exports.ctx, on.owner, on.name)) {
                            checks.append(UnnumberedCheck{ copy: copy, importer: importer, order: ab.order })?;
                        }
                    }
                }
            }
            if (checks.items.len > 0) {
                _.unnumbered_checks.append(UnnumberedChecksEntry{ root: entry.root, checks: move checks })?;
            } else { checks.deinit(); }
        }
        _.copies_that_stay_empty.items.len = 0;
        for (dn of dropped_names) {
            if (on := exports.owner_of_fn(exports.ctx, ModuleRef{ File: dn.exporter }, dn.name)) {
                if (copy := exports.synthetic_id_fn(exports.ctx, on.owner, on.name)) { _.copies_that_stay_empty.append(copy)?; }
            }
        }
        sortAndDedupU32(&_.copies_that_stay_empty);
    }
    fn decide(*_, exports: *const CommonJsExportsView)! {
        _.listImportedNames(exports, _.inputs.written_imports.items, _.inputs.names_read.items)?;
        let place: u32 = 0;
        while ((place as usize) < _.imported_names.items.len) : (place += 1) { _.addImportedName(exports, place)?; }
        let sp: usize = 0;
        while (sp < _.seen_namespaces.items.len) : (sp += 1) { _.addSeenNamespace(exports, sp)?; }
        for (file of _.inputs.imported_files.items) { _.addImportedFile(exports, file)?; }
        _.decideChecks(exports, _.inputs.absent_names.items, _.inputs.linked_importers.items, _.inputs.dropped_names.items)?;
        _.inputs.~init();
        _.inputs = DecisionInputs.init(_.allocator);
    }
    fn seeNamespace(*_, exports: *const CommonJsExportsView, file: FileId)! {
        const place = _.findSeenNamespacePos(file);
        if (place < _.seen_namespaces.items.len && _.seen_namespaces.items[place].file == file) return;
        _.seen_namespaces.insert(place, SeenNamespace{ file: file, names: null })?;
        _.addSeenNamespace(exports, place)?;
    }
    fn decideBehind(*_, exports: *const CommonJsExportsView, module: ModuleRef)! {
        const file: FileId = switch (module) {
            .File f => f,
            .Facade, .Check, .Other => { return; },
        };
        let lo: usize = 0;
        let hi: usize = _.places_by_owner.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.places_by_owner.items[mid].owner < file) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        let at = lo;
        while (at < _.places_by_owner.items.len && _.places_by_owner.items[at].owner == file) : (at += 1) {
            _.addImportedName(exports, _.places_by_owner.items[at].place)?;
        }
        const sp = _.findSeenNamespacePos(file);
        if (sp < _.seen_namespaces.items.len && _.seen_namespaces.items[sp].file == file) { _.addSeenNamespace(exports, sp)?; }
    }
    fn facade(module: ModuleRef): ModuleRef? {
        return switch (module) {
            .File f => if (_.findIndex(f) != null) ModuleRef{ Facade: f } else null,
            .Facade, .Check, .Other => null,
        };
    }
    fn copies(facade_file: FileId): []const SyntheticExportId {
        const idx = (_.findIndex(facade_file)) ?? return [];
        return _.facades.items[idx].copies.items;
    }
    fn facadeExports(facade_file: FileId): []const ModuleExport {
        const idx = (_.findIndex(facade_file)) ?? return [];
        return _.facades.items[idx].exports.items;
    }
    fn hasCapturingFacade(facade_file: FileId): bool {
        const idx = (_.findIndex(facade_file)) ?? return false;
        return _.facades.items[idx].captures;
    }
    fn numberChecks(*_, ctx: *!?, id_of_fn: *const fn (*!?, FileId, FailureOrder): ModuleFailureId)! {
        for (*cc of _.checks.items) { cc.~init(); }
        _.checks.items.len = 0;
        for (*entry of _.unnumbered_checks.items) {
            let numbered = std.array_list.Managed(CheckedCopy).init(_.allocator);
            errdefer numbered.deinit();
            for (uc of entry.checks.items) {
                const fid = id_of_fn(ctx, uc.importer, uc.order);
                numbered.append(CheckedCopy{ copy: uc.copy, failure: fid })?;
            }
            _.checks.append(CheckedCopiesEntry{ root: entry.root, checks: move numbered })?;
            entry.~init();
        }
        _.unnumbered_checks.items.len = 0;
    }
    fn checkedCopies(check_file: FileId): []const CheckedCopy {
        let lo: usize = 0;
        let hi: usize = _.checks.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.checks.items[mid].root < check_file) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < _.checks.items.len && _.checks.items[lo].root == check_file) { return _.checks.items[lo].checks.items; }
        return [];
    }
    fn mayStayEmpty(copy: SyntheticExportId): bool {
        let lo: usize = 0;
        let hi: usize = _.copies_that_stay_empty.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.copies_that_stay_empty.items[mid] < copy) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        return lo < _.copies_that_stay_empty.items.len && _.copies_that_stay_empty.items[lo] == copy;
    }
}
