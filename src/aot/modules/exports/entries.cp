// Source: bun-v1.5.0 src/aot/modules/exports/entries.rs | Eco: decouple

import load_proj from "../../load/project.cp";
import mod_interop from "../interop.cp";

pub const FileId = load_proj.FileId;
pub const FileRole = mod_interop.FileRole;
pub const ImportPhase = mod_interop.ImportPhase;

pub const Atom = u32;
pub const SymbolId = u32;
pub const ImportId = u32;
pub const ExportId = u32;
pub const ExportSpecId = u32;
pub const StmtId = u32;
pub const ScopeId = u32;
pub const ClassId = u32;
pub const FnId = u32;
pub const EnumId = u32;
pub const ModuleDeclId = u32;
pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_EXPORT_EQUALS: Atom = 2;

pub struct Sym { file: FileId, id: SymbolId, }
pub union(enum) SitePart { Specifier: void, Name: u32, Default: void, }
pub struct FailureOrder { site: u32, part: SitePart, }
pub struct ByteRange { start: u32, end: u32, }
pub union(enum) ImportSiteKind { Import: ImportId, ExportFrom: ExportId, ExportStar: StmtId, ImportCall: u32, Other: void, }
pub struct WrittenPart {
    order: FailureOrder,
    site_kind: ImportSiteKind,
    range: ByteRange,

    static fn new(site: usize, part: SitePart, site_kind: ImportSiteKind, range: ByteRange): WrittenPart {
        return WrittenPart{
            order: FailureOrder{ site: site as u32, part: part },
            site_kind: site_kind,
            range: range,
        };
    }
}

pub struct ExportStatement { export_name: Atom, specifier: Atom, }
pub struct CommonJsImport { importer: FileId, exporter: FileId, name: Atom, }
pub struct ImportedNamespaceEntry { site: u32, phase: ImportPhase, }
pub struct IndirectEntry { site: u32, name: Atom, written: WrittenPart?, }
pub union(enum) ExportEntry {
    Local: SymbolId,
    ImportedNamespace: ImportedNamespaceEntry,
    Namespace: u32,
    Indirect: IndirectEntry,
}

pub struct NamedExportEntry { name: Atom, entry: ExportEntry, }
pub struct WrittenImport {
    imported: CommonJsImport,
    written: WrittenPart,
    asked_by: ExportStatement?,
    is_dropped_if_absent: bool,
}

pub struct ExportEntries {
    file: FileId,
    own: std.array_list.Managed(NamedExportEntry),
    stars: std.array_list.Managed(u32),
    commonjs_imports: std.array_list.Managed(WrittenImport),
    drops_absent_exports: bool,

    static fn init(allocator: std.mem.Allocator, file: FileId, drops_absent_exports: bool): ExportEntries {
        return ExportEntries{
            file: file,
            own: std.array_list.Managed(NamedExportEntry).init(allocator),
            stars: std.array_list.Managed(u32).init(allocator),
            commonjs_imports: std.array_list.Managed(WrittenImport).init(allocator),
            drops_absent_exports: drops_absent_exports,
        };
    }

    ~init() {
        _.own.deinit();
        _.stars.deinit();
        _.commonjs_imports.deinit();
    }
}

pub struct CollectedEntries {
    tables: std.array_list.Managed(ExportEntries),
    commonjs_imports: std.array_list.Managed(WrittenImport),
    commonjs_namespace_loads: std.array_list.Managed(FileId),

    static fn init(allocator: std.mem.Allocator): CollectedEntries {
        return CollectedEntries{
            tables: std.array_list.Managed(ExportEntries).init(allocator),
            commonjs_imports: std.array_list.Managed(WrittenImport).init(allocator),
            commonjs_namespace_loads: std.array_list.Managed(FileId).init(allocator),
        };
    }

    ~init() {
        for (*t of _.tables.items) {
            t.~init();
        }
        _.tables.deinit();
        _.commonjs_imports.deinit();
        _.commonjs_namespace_loads.deinit();
    }
}

pub union(enum) ModuleRef { File: FileId, Other: void, }
pub struct SiteRange { start: u32, end: u32, }
pub union(enum) ScannedSite {
    Module: ModuleRef,
    Candidates: SiteRange,
    Unresolved: void,
    AllModules: void,
    Erased: void,

    fn isErased(): bool {
        return switch (_) {
            .Erased => true,
            .Module, .Candidates, .Unresolved, .AllModules => false,
        };
    }
}

pub struct SpelledModule { module: ModuleRef, }
pub struct FileScanView { sites: []const ScannedSite, spellings: []const SpelledModule, }
pub union(enum) ImportSpecifier { Constant: Atom, Other: void, }
pub struct ImportSiteInfo { kind: ImportSiteKind, specifier: ImportSpecifier, }
pub struct ImportedNameItem { name: Atom, part: SitePart, range: ByteRange, }
pub union(enum) ImportedItem { Name: ImportedNameItem, Namespace: void, }
pub struct DeclImportedItem { decl: Decl, item: ImportedItem, }
pub union(enum) Decl {
    ExportSpec: ExportSpecId,
    ExportStarAs: StmtId,
    Var: u32,
    Fn: FnId,
    Class: ClassId,
    Enum: EnumId,
    Module: ModuleDeclId,
    ImportEquals: u32,
    ExportExpr: u32,
    ImportDefault: ImportId,
    ImportNamespace: ImportId,
    ImportSpec: u32,
    Other: void,

    fn eql(other: Decl): bool {
        return std.meta.eql(_, other);
    }
}

pub struct Redeclaration { symbol: SymbolId, decl: Decl, }

fn lessThanRedeclaration(ctx: void, a: Redeclaration, b: Redeclaration): bool {
    * = ctx;
    return a.symbol < b.symbol;
}

pub struct ExportTableEntry { name: Atom, symbol: SymbolId, }
pub struct ExportStarEntry { container: SymbolId, statement: StmtId, }
pub struct ExportSpecInfo { export_id: ExportId, local: Atom, type_only: bool, start: u32, end: u32, }
pub struct ExportDeclInfo { type_only: bool, has_module_specifier: bool, items_start: u32, }
pub struct ImportSpecInfo { import_id: ImportId, imported: Atom, }
pub union(enum) Binding { Symbol: SymbolId, Other: void, }
pub enum BindingKind: u8 { Import = 0, Other = 1, }
pub union(enum) ImportedName { Name: Atom, Namespace: void, }
pub struct FoundImportDecl { import_id: ImportId, imported: ImportedName, }
pub struct EntriesView {
    ctx: *!?,
    compiled_files: []const FileId,
    record_files: []const FileId,
    typescript_drops_absent_exports: bool,
    is_library_file_fn: *const fn (*!?, FileId): bool,
    file_role_fn: *const fn (*!?, FileId): FileRole,
    is_js_fn: *const fn (*!?, FileId): bool,
    scan_of_fn: *const fn (*!?, FileId): FileScanView,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteInfo,
    import_site_index_fn: *const fn (*!?, FileId, ImportSiteKind): usize?,
    find_commonjs_file_fn: *const fn (*!?, ModuleRef): FileId?,
    table_file_fn: *const fn (*!?, ModuleRef): FileId?,
    is_replaced_by_object_fn: *const fn (*!?, ModuleRef): bool,
    import_count_fn: *const fn (*!?, FileId): u32,
    imported_items_fn: *const fn (*!?, FileId, ImportId): []const DeclImportedItem,
    declared_symbol_fn: *const fn (*!?, FileId, Decl): SymbolId?,
    find_imported_value_site_fn: *const fn (*!?, FileId, ImportId, SymbolId): usize?,
    import_phase_fn: *const fn (*!?, FileId, ImportId): ImportPhase,
    redeclarations_fn: *const fn (*!?, FileId): []const Redeclaration,
    symbol_decls_fn: *const fn (*!?, FileId, SymbolId): []const Decl,
    file_exports_table_fn: *const fn (*!?, FileId): []const ExportTableEntry,
    file_symbol_fn: *const fn (*!?, FileId): SymbolId,
    export_stars_fn: *const fn (*!?, FileId): []const ExportStarEntry,
    exported_variable_fn: *const fn (*!?, FileId, Decl): SymbolId?,
    symbol_scope_fn: *const fn (*!?, FileId, SymbolId): ScopeId?,
    scope_local_lookup_fn: *const fn (*!?, FileId, ScopeId, SymbolId): SymbolId?,
    first_enum_producing_decl_fn: *const fn (*!?, FileId, SymbolId): Decl?,
    first_code_producing_decl_fn: *const fn (*!?, FileId, SymbolId): Decl?,
    class_is_ambient_fn: *const fn (*!?, FileId, ClassId): bool,
    fn_produces_code_fn: *const fn (*!?, FileId, FnId): bool,
    enum_is_ambient_fn: *const fn (*!?, FileId, EnumId): bool,
    makes_namespace_object_fn: *const fn (*!?, FileId, ModuleDeclId): bool,
    export_spec_info_fn: *const fn (*!?, FileId, ExportSpecId): ExportSpecInfo,
    export_decl_info_fn: *const fn (*!?, FileId, ExportId): ExportDeclInfo,
    exported_binding_fn: *const fn (*!?, FileId, ExportSpecId): Binding,
    binding_kind_fn: *const fn (*!?, FileId, SymbolId): BindingKind,
    import_spec_info_fn: *const fn (*!?, FileId, u32): ImportSpecInfo,
    has_runtime_value_fn: *const fn (*!?, FileId, SymbolId): bool,
    may_name_value_fn: *const fn (*!?, Sym): bool,
}

pub fn collectNamespaceLoads(allocator: std.mem.Allocator, view: *const EntriesView): (std.array_list.Managed(FileId))! {
    let loads = std.array_list.Managed(FileId).init(allocator);
    errdefer loads.deinit();
    for (file of view.compiled_files) {
        const scan = view.scan_of_fn(view.ctx, file);
        const sites = view.import_sites_fn(view.ctx, file);
        const n = if (sites.len < scan.sites.len) sites.len else scan.sites.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            switch (sites[i].kind) {
                .ImportCall, .ExportStar => {},
                .Import, .ExportFrom, .Other => continue,
            }
            switch (scan.sites[i]) {
                .Module mod => {
                    if (cjs := view.find_commonjs_file_fn(view.ctx, mod)) {
                        loads.append(cjs)?;
                    }
                },
                .Candidates range => {
                    let k: usize = range.start as usize;
                    const end: usize = range.end as usize;
                    while (k < end && k < scan.spellings.len) : (k += 1) {
                        if (cjs := view.find_commonjs_file_fn(view.ctx, scan.spellings[k].module)) {
                            loads.append(cjs)?;
                        }
                    }
                },
                .Unresolved, .AllModules, .Erased => {},
            }
        }
    }
    return move loads;
}

pub struct EntryCollector {
    allocator: std.mem.Allocator,
    view: *const EntriesView,
    file: FileId,
    scan: FileScanView,
    sites: []const ImportSiteInfo,
    drops_absent_exports: bool,

    fn exportingFileAt(site: usize): FileId? {
        if (site >= _.scan.sites.len) return null;
        return switch (_.scan.sites[site]) {
            .Module mod => {
                if (f := _.view.find_commonjs_file_fn(_.view.ctx, mod)) return f;
                return _.view.table_file_fn(_.view.ctx, mod);
            },
            .Candidates, .Unresolved, .AllModules, .Erased => null,
        };
    }

    fn addNamesOfImport(id: ImportId, imports: *std.array_list.Managed(WrittenImport))! {
        const site_kind = ImportSiteKind{ Import: id };
        const site = (_.view.import_site_index_fn(_.view.ctx, _.file, site_kind)) ?? return;
        const exporter = (_.exportingFileAt(site)) ?? return;
        const items = _.view.imported_items_fn(_.view.ctx, _.file, id);
        for (pair of items) {
            const name_item: ImportedNameItem = switch (pair.item) {
                .Name ni => ni,
                .Namespace => continue,
            };
            const sym = (_.view.declared_symbol_fn(_.view.ctx, _.file, pair.decl)) ?? continue;
            if (_.view.find_imported_value_site_fn(_.view.ctx, _.file, id, sym) != null) {
                imports.append(WrittenImport{
                    imported: CommonJsImport{
                        importer: _.file,
                        exporter: exporter,
                        name: name_item.name,
                    },
                    written: WrittenPart.new(site, name_item.part, site_kind, name_item.range),
                    asked_by: null,
                    is_dropped_if_absent: false,
                })?;
            }
        }
    }

    fn collectCommonJsImports(own_entries: []const NamedExportEntry, has_stars: bool): (std.array_list.Managed(WrittenImport))! {
        let imports = std.array_list.Managed(WrittenImport).init(_.allocator);
        errdefer imports.deinit();
        const import_count = _.view.import_count_fn(_.view.ctx, _.file);
        let idx: u32 = 0;
        while (idx < import_count) : (idx += 1) {
            _.addNamesOfImport(idx, &imports)?;
        }
        for (item of own_entries) {
            const indirect: IndirectEntry = switch (item.entry) {
                .Indirect ind => ind,
                .Local, .ImportedNamespace, .Namespace => continue,
            };
            const asked_by: ExportStatement? = if ((indirect.site as usize) < _.sites.len)
                switch (_.sites[indirect.site as usize].specifier) {
                    .Constant spec => ExportStatement{ export_name: item.name, specifier: spec },
                    .Other => null,
                }
            else
                null;
            if (written := indirect.written) {
                if (exporter := _.exportingFileAt(indirect.site as usize)) {
                    imports.append(WrittenImport{
                        imported: CommonJsImport{
                            importer: _.file,
                            exporter: exporter,
                            name: indirect.name,
                        },
                        written: written,
                        asked_by: asked_by,
                        is_dropped_if_absent: _.drops_absent_exports || has_stars,
                    })?;
                }
            } else {
                for (*imp of imports.items) {
                    if (imp.written.order.site == indirect.site && imp.imported.name == indirect.name && imp.asked_by == null) {
                        imp.asked_by = asked_by;
                        imp.is_dropped_if_absent = _.drops_absent_exports;
                        break;
                    }
                }
            }
        }
        return move imports;
    }

    fn collectOwnEntries(): (std.array_list.Managed(NamedExportEntry))! {
        let out = std.array_list.Managed(NamedExportEntry).init(_.allocator);
        errdefer out.deinit();
        const raw_redecl = _.view.redeclarations_fn(_.view.ctx, _.file);
        let rejected = std.array_list.Managed(Redeclaration).init(_.allocator);
        defer rejected.deinit();
        rejected.appendSlice(raw_redecl)?;
        const empty_ctx: void = undefined;
        std.sort.pdq(Redeclaration, rejected.items, empty_ctx, lessThanRedeclaration);

        const table = _.view.file_exports_table_fn(_.view.ctx, _.file);
        for (row of table) {
            if (row.name == KNOWN_EXPORT_EQUALS) continue;
            let found_entry: ExportEntry? = null;
            const decls = _.view.symbol_decls_fn(_.view.ctx, _.file, row.symbol);
            for (decl of decls) {
                if (entry := _.declarationEntry(row.symbol, decl)) {
                    found_entry = entry;
                    break;
                }
            }
            if (found_entry == null) {
                let lo: usize = 0;
                let hi: usize = rejected.items.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (rejected.items[mid].symbol < row.symbol) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                let k = lo;
                while (k < rejected.items.len && rejected.items[k].symbol == row.symbol) : (k += 1) {
                    if (entry := _.declarationEntry(row.symbol, rejected.items[k].decl)) {
                        found_entry = entry;
                        break;
                    }
                }
            }
            if (entry := found_entry) {
                out.append(NamedExportEntry{ name: row.name, entry: entry })?;
            }
        }
        return move out;
    }

    fn collectStars(): (std.array_list.Managed(u32))! {
        let out = std.array_list.Managed(u32).init(_.allocator);
        errdefer out.deinit();
        const file_sym = _.view.file_symbol_fn(_.view.ctx, _.file);
        const stars = _.view.export_stars_fn(_.view.ctx, _.file);
        for (star of stars) {
            if (star.container != file_sym) continue;
            const kind = ImportSiteKind{ ExportStar: star.statement };
            const site = (_.view.import_site_index_fn(_.view.ctx, _.file, kind)) ?? continue;
            if (site >= _.scan.sites.len) continue;
            const is_loaded = switch (_.scan.sites[site]) {
                .Module => true,
                .Candidates, .Unresolved, .AllModules, .Erased => false,
            };
            if (is_loaded) {
                out.append(site as u32)?;
            }
        }
        return move out;
    }

    fn declarationEntry(symbol: SymbolId, declaration: Decl): ExportEntry? {
        return switch (declaration) {
            .ExportSpec spec => _.specifierEntry(symbol, spec),
            .ExportStarAs stmt => {
                const site = (_.findValueSite(ImportSiteKind{ ExportStar: stmt }, symbol)) ?? return null;
                return ExportEntry{ Namespace: site };
            },
            .Enum, .Module => {
                if (!_.decidesItsExport(declaration)) return null;
                const local = (_.view.exported_variable_fn(_.view.ctx, _.file, declaration)) ?? return null;
                return ExportEntry{ Local: local };
            },
            .Var, .Fn, .Class, .ImportEquals, .ExportExpr => {
                const local = (_.view.exported_variable_fn(_.view.ctx, _.file, declaration)) ?? return null;
                return ExportEntry{ Local: local };
            },
            .ImportDefault, .ImportNamespace, .ImportSpec, .Other => null,
        };
    }

    fn decidesItsExport(declaration: Decl): bool {
        const binding = (_.view.declared_symbol_fn(_.view.ctx, _.file, declaration)) ?? return true;
        const scope = (_.view.symbol_scope_fn(_.view.ctx, _.file, binding)) ?? return true;
        const local = (_.view.scope_local_lookup_fn(_.view.ctx, _.file, scope, binding)) ?? binding;
        const first_opt = _.view.first_enum_producing_decl_fn(_.view.ctx, _.file, local)
            ?? _.view.first_code_producing_decl_fn(_.view.ctx, _.file, local);
        if (first := first_opt) {
            return first.eql(declaration);
        }
        return true;
    }

    fn producesCode(declaration: Decl): bool {
        return switch (declaration) {
            .Class c => !_.view.class_is_ambient_fn(_.view.ctx, _.file, c),
            .Fn f => _.view.fn_produces_code_fn(_.view.ctx, _.file, f),
            .Enum e => !_.view.enum_is_ambient_fn(_.view.ctx, _.file, e),
            .Module m => _.view.makes_namespace_object_fn(_.view.ctx, _.file, m),
            .ExportSpec, .ExportStarAs, .Var, .ImportEquals, .ExportExpr, .ImportDefault, .ImportNamespace, .ImportSpec, .Other => false,
        };
    }

    fn specifierEntry(alias: SymbolId, specifier: ExportSpecId): ExportEntry? {
        const item = _.view.export_spec_info_fn(_.view.ctx, _.file, specifier);
        const exp = _.view.export_decl_info_fn(_.view.ctx, _.file, item.export_id);
        if (item.type_only || exp.type_only) return null;
        if (!exp.has_module_specifier) {
            return switch (_.view.exported_binding_fn(_.view.ctx, _.file, specifier)) {
                .Symbol local => _.localEntry(local),
                .Other => null,
            };
        }
        const site_kind = ImportSiteKind{ ExportFrom: item.export_id };
        const site = (_.findValueSite(site_kind, alias)) ?? return null;
        const part = SitePart{ Name: specifier - exp.items_start };
        const written = WrittenPart.new(site as usize, part, site_kind, ByteRange{ start: item.start, end: item.end });
        return ExportEntry{
            Indirect: IndirectEntry{
                site: site,
                name: item.local,
                written: written,
            },
        };
    }

    fn findImportDeclaration(local: SymbolId): FoundImportDecl? {
        if (_.view.binding_kind_fn(_.view.ctx, _.file, local) != .Import) return null;
        const decls = _.view.symbol_decls_fn(_.view.ctx, _.file, local);
        for (declaration of decls) {
            const sym = (_.view.declared_symbol_fn(_.view.ctx, _.file, declaration)) ?? continue;
            if (sym != local) continue;
            switch (declaration) {
                .ImportDefault imp => return FoundImportDecl{ import_id: imp, imported: ImportedName{ Name: KNOWN_DEFAULT } },
                .ImportNamespace imp => return FoundImportDecl{ import_id: imp, imported: ImportedName{ Namespace: {} } },
                .ImportSpec spec => {
                    const info = _.view.import_spec_info_fn(_.view.ctx, _.file, spec);
                    return FoundImportDecl{ import_id: info.import_id, imported: ImportedName{ Name: info.imported } };
                },
                .ExportSpec, .ExportStarAs, .Var, .Fn, .Class, .Enum, .Module, .ImportEquals, .ExportExpr, .Other => {},
            }
        }
        return null;
    }

    fn localEntry(local: SymbolId): ExportEntry? {
        const found_opt = _.findImportDeclaration(local);
        if (found_opt == null) {
            if (_.view.has_runtime_value_fn(_.view.ctx, _.file, local)) {
                return ExportEntry{ Local: local };
            }
            return null;
        }
        const found = found_opt.?;
        const site = (_.view.find_imported_value_site_fn(_.view.ctx, _.file, found.import_id, local)) ?? return null;
        if (site < _.scan.sites.len) {
            switch (_.scan.sites[site]) {
                .Module target => {
                    if (_.view.is_replaced_by_object_fn(_.view.ctx, target)) {
                        return ExportEntry{ Local: local };
                    }
                },
                .Candidates, .Unresolved, .AllModules, .Erased => {},
            }
        }
        const site_u32: u32 = site as u32;
        return switch (found.imported) {
            .Namespace => ExportEntry{
                ImportedNamespace: ImportedNamespaceEntry{
                    site: site_u32,
                    phase: _.view.import_phase_fn(_.view.ctx, _.file, found.import_id),
                },
            },
            .Name name => ExportEntry{
                Indirect: IndirectEntry{
                    site: site_u32,
                    name: name,
                    written: null,
                },
            },
        };
    }

    fn findValueSite(kind: ImportSiteKind, alias: SymbolId): u32? {
        const site = (_.view.import_site_index_fn(_.view.ctx, _.file, kind)) ?? return null;
        const is_checked = _.view.file_role_fn(_.view.ctx, _.file) == .Checked;
        const is_type = is_checked && !_.view.may_name_value_fn(_.view.ctx, Sym{ file: _.file, id: alias });
        const is_erased = is_type || (site < _.scan.sites.len && _.scan.sites[site].isErased());
        if (is_erased) return null;
        return site as u32;
    }
}

pub fn collectExportEntries(allocator: std.mem.Allocator, view: *const EntriesView): CollectedEntries! {
    let result = CollectedEntries.init(allocator);
    errdefer result.~init();
    for (rec_file of view.record_files) {
        const file = (view.table_file_fn(view.ctx, ModuleRef{ File: rec_file })) ?? continue;
        const drops = view.typescript_drops_absent_exports && !view.is_js_fn(view.ctx, file);
        let entry = ExportEntries.init(allocator, file, drops);
        errdefer entry.~init();
        if (view.file_role_fn(view.ctx, file) != .TypesOnly && !view.is_library_file_fn(view.ctx, file)) {
            const collector = EntryCollector{
                allocator: allocator,
                view: view,
                file: file,
                scan: view.scan_of_fn(view.ctx, file),
                sites: view.import_sites_fn(view.ctx, file),
                drops_absent_exports: drops,
            };
            let own = collector.collectOwnEntries()?;
            entry.own.deinit();
            entry.own = move own;
            let stars = collector.collectStars()?;
            entry.stars.deinit();
            entry.stars = move stars;
            const has_stars = entry.stars.items.len > 0;
            let cjs = collector.collectCommonJsImports(entry.own.items, has_stars)?;
            result.commonjs_imports.appendSlice(cjs.items)?;
            cjs.deinit();
        }
        result.tables.append(move entry)?;
    }
    let loads = collectNamespaceLoads(allocator, view)?;
    result.commonjs_namespace_loads.deinit();
    result.commonjs_namespace_loads = move loads;
    return move result;
}
