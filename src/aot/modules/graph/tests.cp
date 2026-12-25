// Source: bun-v1.5.0 src/aot/modules/graph/tests.rs | Eco: decouple

pub const ModuleKind = enum(u8) {
    source_text = 0,
    common_js = 1,
    data = 2,
    runtime_source = 3,
    runtime = 4,
    external_host_value = 5,
    external_uncompiled = 6,
};

pub const RequireResult = enum(u8) {
    namespace = 0,
    default_export = 1,
};

pub const ImportPhase = enum(u8) {
    evaluation = 0,
    defer_phase = 1,
};

pub const ModuleRequestKind = enum(u8) {
    import_req = 0,
    require_req = 1,
};

pub const RuntimeModule = enum(u8) {
    node_fs = 0,
    node_path = 1,
};

pub const ExternalKind = enum(u8) {
    host_value = 0,
    uncompiled_code = 1,
};

pub const JsxImport = enum(u8) {
    jsx = 0,
    jsx_dev = 1,
    fragment = 2,
};

pub struct FileId {
    raw: u32,

    fn eql(other: FileId): bool {
        return _.raw == other.raw;
    }
}

pub struct SymbolId {
    raw: u32,
}

pub struct ExprId {
    raw: u32,
}

pub struct ImportId {
    raw: u32,
}

pub struct Sym {
    file: FileId,
    id: SymbolId,

    fn eql(other: Sym): bool {
        return _.file.raw == other.file.raw && _.id.raw == other.id.raw;
    }
}

pub const ModuleRef = union(enum) {
    file: FileId,
    runtime: RuntimeModule,
    external: struct {
        importer: FileId,
        specifier: []const u8,
    },

    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .file => |lhs| switch (other) {
                .file => |rhs| lhs.raw == rhs.raw,
                else => false,
            },
            .runtime => |lhs| switch (other) {
                .runtime => |rhs| lhs == rhs,
                else => false,
            },
            .external => |lhs| switch (other) {
                .external => |rhs| lhs.importer.raw == rhs.importer.raw && std.mem.eql(u8, lhs.specifier, rhs.specifier),
                else => false,
            },
        };
    }
};

pub const ExportOrigin = union(enum) {
    own,
    star: bool,
};

pub const ExportBinding = union(enum) {
    variable: Sym,
    namespace: struct {
        module: ModuleRef,
        phase: ImportPhase,
    },

    fn eql(other: ExportBinding): bool {
        return switch (_) {
            .variable => |lhs| switch (other) {
                .variable => |rhs| lhs.eql(rhs),
                else => false,
            },
            .namespace => |lhs| switch (other) {
                .namespace => |rhs| lhs.module.eql(rhs.module) && lhs.phase == rhs.phase,
                else => false,
            },
        };
    }
};

pub const ExportLookup = union(enum) {
    found: ExportBinding,
    absent,
    unknown,

    fn eql(other: ExportLookup): bool {
        return switch (_) {
            .found => |lhs| switch (other) {
                .found => |rhs| lhs.eql(rhs),
                else => false,
            },
            .absent => switch (other) {
                .absent => true,
                else => false,
            },
            .unknown => switch (other) {
                .unknown => true,
                else => false,
            },
        };
    }
};

pub struct ModuleExport {
    name: []const u8,
    binding: ExportBinding,
    origin: ExportOrigin = .own,
    is_read_from_object: bool = true,
}

pub struct Interop {
    kind: ModuleKind = .source_text,
    require_result: RequireResult = .namespace,

    static const ES_MODULE: Interop = Interop{ kind: .source_text, require_result: .namespace };
    static const RUNTIME: Interop = Interop{ kind: .runtime, require_result: .namespace };
    static const RUNTIME_SOURCE: Interop = Interop{ kind: .runtime_source, require_result: .namespace };

    static fn ofExternal(ext: ExternalKind): Interop {
        return switch (ext) {
            .host_value => Interop{ kind: .external_host_value, require_result: .default_export },
            .uncompiled_code => Interop{ kind: .external_uncompiled, require_result: .namespace },
        };
    }

    fn eql(other: Interop): bool {
        return _.kind == other.kind && _.require_result == other.require_result;
    }
}

pub const ImportSiteKind = union(enum) {
    import_stmt: ImportId,
    require_call: ExprId,
    import_call: ExprId,

    fn eql(other: ImportSiteKind): bool {
        return switch (_) {
            .import_stmt => |lhs| switch (other) {
                .import_stmt => |rhs| lhs.raw == rhs.raw,
                else => false,
            },
            .require_call => |lhs| switch (other) {
                .require_call => |rhs| lhs.raw == rhs.raw,
                else => false,
            },
            .import_call => |lhs| switch (other) {
                .import_call => |rhs| lhs.raw == rhs.raw,
                else => false,
            },
        };
    }
};

pub struct SpelledModule {
    spelling: u32,
    module: ModuleRef,
    is_left_to_loader: bool = false,

    fn eql(other: SpelledModule): bool {
        return _.spelling == other.spelling && _.module.eql(other.module) && _.is_left_to_loader == other.is_left_to_loader;
    }
}

pub const StoredSiteAnswer = union(enum) {
    all_modules,
    erased,
    module: ModuleRef,
    failed: u32,
    candidates: struct {
        start: usize,
        end: usize,
    },
};

pub const SiteAnswer = union(enum) {
    computed_all,
    computed_modules: []const SpelledModule,
    erased,
    module: ModuleRef,
    failed: u32,
};

pub const ImportBinding = union(enum) {
    local,
    unused,
    unbound,
    variable: Sym,
    synthetic: u32,

    fn eql(other: ImportBinding): bool {
        return switch (_) {
            .local => switch (other) { .local => true, else => false },
            .unused => switch (other) { .unused => true, else => false },
            .unbound => switch (other) { .unbound => true, else => false },
            .variable => |lhs| switch (other) { .variable => |rhs| lhs.eql(rhs), else => false },
            .synthetic => |lhs| switch (other) { .synthetic => |rhs| lhs == rhs, else => false },
        };
    }
};

pub struct SiteEntry {
    site: ImportSiteKind,
    answer: StoredSiteAnswer,
}

pub struct MemberEntry {
    expr: ExprId,
    binding: ImportBinding,
    target_module: ModuleRef,
    request_kind: ModuleRequestKind,
}

pub struct ImportSymbolEntry {
    symbol: SymbolId,
    binding: ImportBinding,
}

pub struct JsxEntry {
    kind: JsxImport,
    binding: ImportBinding,
}

pub struct Holder {
    symbol: SymbolId,
    call: ExprId,
    target: ModuleRef,
    is_needed_as_value: bool,

    fn eql(other: Holder): bool {
        return _.symbol.raw == other.symbol.raw &&
            _.call.raw == other.call.raw &&
            _.target.eql(other.target) &&
            _.is_needed_as_value == other.is_needed_as_value;
    }
}

pub struct RequiredName {
    module: ModuleRef,
    name: []const u8,

    fn eql(other: RequiredName): bool {
        return _.module.eql(other.module) && std.mem.eql(u8, _.name, other.name);
    }
}

pub struct SyntheticExport {
    module: ModuleRef,
    name: []const u8,
    is_known_member: bool,
    is_replaceable: bool,

    fn eql(other: SyntheticExport): bool {
        return _.module.eql(other.module) &&
            std.mem.eql(u8, _.name, other.name) &&
            _.is_known_member == other.is_known_member &&
            _.is_replaceable == other.is_replaceable;
    }
}

pub struct ModuleFailure {
    importer: FileId,
    site: ImportSiteKind,
    specifier: []const u8,
}

pub struct ExternalKindEntry {
    importer: FileId,
    specifier: []const u8,
    kind: ExternalKind,
}

pub struct FileRow {
    file: FileId,
    interop: Interop = Interop.ES_MODULE,
    runtime_module: RuntimeModule? = null,
    is_library: bool = false,
    has_dynamic_names: bool = false,
    has_top_level_await: bool = false,
    has_no_side_effects: bool = false,
    is_left_to_loader: bool = false,
    requests: std.array_list.Managed(ModuleRef),
    sites: std.array_list.Managed(SiteEntry),
    spellings: std.array_list.Managed(SpelledModule),
    imports: std.array_list.Managed(ImportSymbolEntry),
    members: std.array_list.Managed(MemberEntry),
    jsx: std.array_list.Managed(JsxEntry),
    holders: std.array_list.Managed(Holder),
    exports: std.array_list.Managed(ModuleExport),
    unread_exports: std.array_list.Managed(SymbolId),
    names_left_out: std.array_list.Managed([]const u8),
    required_names: std.array_list.Managed(RequiredName),

    static fn init(allocator: std.mem.Allocator, file: FileId): FileRow {
        return FileRow{
            file: file,
            requests: std.array_list.Managed(ModuleRef).init(allocator),
            sites: std.array_list.Managed(SiteEntry).init(allocator),
            spellings: std.array_list.Managed(SpelledModule).init(allocator),
            imports: std.array_list.Managed(ImportSymbolEntry).init(allocator),
            members: std.array_list.Managed(MemberEntry).init(allocator),
            jsx: std.array_list.Managed(JsxEntry).init(allocator),
            holders: std.array_list.Managed(Holder).init(allocator),
            exports: std.array_list.Managed(ModuleExport).init(allocator),
            unread_exports: std.array_list.Managed(SymbolId).init(allocator),
            names_left_out: std.array_list.Managed([]const u8).init(allocator),
            required_names: std.array_list.Managed(RequiredName).init(allocator),
        };
    }

    ~init() {
        _.requests.deinit();
        _.sites.deinit();
        _.spellings.deinit();
        _.imports.deinit();
        _.members.deinit();
        _.jsx.deinit();
        _.holders.deinit();
        _.exports.deinit();
        _.unread_exports.deinit();
        _.names_left_out.deinit();
        _.required_names.deinit();
    }
}

pub struct ModuleGraph {
    file_count: usize,
    rows: std.array_list.Managed(FileRow),
    other_modules: std.array_list.Managed(ModuleRef),
    external_kinds: std.array_list.Managed(ExternalKindEntry),
    mocked_library_modules: std.array_list.Managed(RuntimeModule),
    files_that_sites_name: std.array_list.Managed(bool),
    is_code_of_program: std.array_list.Managed(bool),
    synthetic_exports: std.array_list.Managed(SyntheticExport),
    errors: std.array_list.Managed(ModuleFailure),
    failures: std.array_list.Managed(ModuleFailure),
    any_module_loads_again: bool = false,

    static fn init(allocator: std.mem.Allocator, file_count: usize): ModuleGraph! {
        let g = ModuleGraph{
            file_count: file_count,
            rows: std.array_list.Managed(FileRow).init(allocator),
            other_modules: std.array_list.Managed(ModuleRef).init(allocator),
            external_kinds: std.array_list.Managed(ExternalKindEntry).init(allocator),
            mocked_library_modules: std.array_list.Managed(RuntimeModule).init(allocator),
            files_that_sites_name: std.array_list.Managed(bool).init(allocator),
            is_code_of_program: std.array_list.Managed(bool).init(allocator),
            synthetic_exports: std.array_list.Managed(SyntheticExport).init(allocator),
            errors: std.array_list.Managed(ModuleFailure).init(allocator),
            failures: std.array_list.Managed(ModuleFailure).init(allocator),
        };
        errdefer g.~init();
        g.files_that_sites_name.appendNTimes(false, file_count)?;
        g.is_code_of_program.appendNTimes(true, file_count)?;
        return g;
    }

    ~init() {
        for (*row of _.rows.items) {
            row.~init();
        }
        _.rows.deinit();
        _.other_modules.deinit();
        _.external_kinds.deinit();
        _.mocked_library_modules.deinit();
        _.files_that_sites_name.deinit();
        _.is_code_of_program.deinit();
        _.synthetic_exports.deinit();
        _.errors.deinit();
        _.failures.deinit();
    }

    fn rowIndex(file: FileId): usize? {
        let idx: usize = 0;
        while (idx < _.rows.items.len) : (idx += 1) {
            if (_.rows.items[idx].file.raw == file.raw) return idx;
        }
        return null;
    }

    fn hasRecord(file: FileId): bool {
        return _.rowIndex(file) != null;
    }

    fn kind(file: FileId): ModuleKind! {
        if (idx := _.rowIndex(file)) {
            return _.rows.items[idx].interop.kind;
        }
        return error.FileWithoutModuleRecord;
    }

    fn interop(module: ModuleRef): Interop {
        switch (module) {
            .file => |f| {
                if (idx := _.rowIndex(f)) return _.rows.items[idx].interop;
                return Interop.ES_MODULE;
            },
            .runtime => return Interop.RUNTIME,
            .external => |ext| {
                if (ek := _.externalKind(module)) return Interop.ofExternal(ek);
                * = ext;
                return Interop.ES_MODULE;
            },
        }
    }

    fn externalKind(module: ModuleRef): ExternalKind? {
        switch (module) {
            .external => |ext| {
                for (entry of _.external_kinds.items) {
                    if (entry.importer.raw == ext.importer.raw && std.mem.eql(u8, entry.specifier, ext.specifier)) {
                        return entry.kind;
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    fn findExport(module: ModuleRef, name: []const u8): ExportLookup {
        const file_id = switch (module) {
            .file => |f| f,
            else => return .unknown,
        };
        const idx = _.rowIndex(file_id) ?? return .unknown;
        const row = _.rows.items[idx];
        if (row.interop.kind == .common_js) return .unknown;
        for (exp of row.exports.items) {
            if (std.mem.eql(u8, exp.name, name)) {
                switch (exp.origin) {
                    .star => |can_be_ambiguous| {
                        if (can_be_ambiguous) return .unknown;
                    },
                    .own => {},
                }
                return .{ .found = exp.binding };
            }
        }
        if (std.mem.eql(u8, name, "__esModule")) return .unknown;
        if (row.has_dynamic_names && !std.mem.eql(u8, name, "default")) return .unknown;
        return .absent;
    }

    fn siteAnswer(file: FileId, site: ImportSiteKind): SiteAnswer! {
        const idx = _.rowIndex(file) ?? return error.FileWithoutModuleRecord;
        const row = _.rows.items[idx];
        for (entry of row.sites.items) {
            if (entry.site.eql(site)) {
                return switch (entry.answer) {
                    .all_modules => .computed_all,
                    .erased => .erased,
                    .module => |m| .{ .module = m },
                    .failed => |fid| .{ .failed = fid },
                    .candidates => |range| .{ .computed_modules = row.spellings.items[range.start..range.end] },
                };
            }
        }
        return error.NoLiveImportSite;
    }

    fn memberBinding(file: FileId, expr: ExprId): ImportBinding? {
        const idx = _.rowIndex(file) ?? return null;
        const row = _.rows.items[idx];
        for (m of row.members.items) {
            if (m.expr.raw == expr.raw) {
                if (m.request_kind == .require_req) {
                    if (_.interop(m.target_module).kind == .common_js) return null;
                }
                return m.binding;
            }
        }
        return null;
    }

    fn importBinding(file: FileId, sym: SymbolId): ImportBinding {
        const idx = _.rowIndex(file) ?? return .local;
        const row = _.rows.items[idx];
        for (imp of row.imports.items) {
            if (imp.symbol.raw == sym.raw) return imp.binding;
        }
        return .local;
    }

    fn jsxBinding(file: FileId, jsx_kind: JsxImport): ImportBinding! {
        const idx = _.rowIndex(file) ?? return error.FileWithoutModuleRecord;
        const row = _.rows.items[idx];
        for (entry of row.jsx.items) {
            if (entry.kind == jsx_kind) return entry.binding;
        }
        return error.UnusedJsxImport;
    }

    fn isFoundByComputedNamesAlone(file: FileId): bool {
        const idx = _.rowIndex(file) ?? return false;
        const row = _.rows.items[idx];
        if (file.raw >= _.files_that_sites_name.items.len) return false;
        if (_.files_that_sites_name.items[file.raw]) return false;
        if (row.interop.kind == .data) return true;
        return _.is_code_of_program.items[file.raw];
    }

    fn isEveryExportAskedFor(module: ModuleRef): bool {
        * = module;
        return _.any_module_loads_again;
    }

    fn finishMocks(*_) {
        let items = _.mocked_library_modules.items;
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            let j: usize = i + 1;
            while (j < items.len) : (j += 1) {
                if (@intFromEnum(items[j]) < @intFromEnum(items[i])) {
                    const tmp = items[i];
                    items[i] = items[j];
                    items[j] = tmp;
                }
            }
        }
        let write_idx: usize = 0;
        i = 0;
        while (i < items.len) : (i += 1) {
            if (write_idx == 0 || items[write_idx - 1] != items[i]) {
                items[write_idx] = items[i];
                write_idx += 1;
            }
        }
        _.mocked_library_modules.shrinkRetainingCapacity(write_idx);
    }
}

fn removeUnreadDataExports(rows: []FileRow)! {
    for (*row of rows) {
        if (row.interop.kind != .data || row.is_left_to_loader) continue;
        let write_idx: usize = 0;
        for (exp of row.exports.items) {
            const is_kept = std.mem.eql(u8, exp.name, "default") || std.mem.eql(u8, exp.name, "__esModule");
            if (is_kept) {
                row.exports.items[write_idx] = exp;
                write_idx += 1;
            } else {
                switch (exp.binding) {
                    .variable => |sym| row.unread_exports.append(sym.id)?,
                    else => {},
                }
                row.names_left_out.append(exp.name)?;
            }
        }
        row.exports.shrinkRetainingCapacity(write_idx);
    }
}

fn fileModule(raw: u32): ModuleRef {
    return .{ .file = FileId{ raw: raw } };
}

fn varBinding(file: u32, id: u32): ExportBinding {
    return .{ .variable = Sym{ file: FileId{ raw: file }, id: SymbolId{ raw: id } } };
}

fn nsBinding(file: u32): ExportBinding {
    return .{ .namespace = .{ .module = fileModule(file), .phase = .evaluation } };
}

pub fn testFindExportCodeUnitsDynamicAmbiguousAndEsModule()! {
    const alloc = std.testing.allocator;
    let graph = ModuleGraph.init(alloc, 3)?;
    defer graph.~init();

    let first = FileRow.init(alloc, FileId{ raw: 0 });
    errdefer first.~init();
    first.exports.append(ModuleExport{ name: "a", binding: varBinding(0, 1) })?;
    first.exports.append(ModuleExport{ name: "c", binding: varBinding(0, 2) })?;
    graph.rows.append(move first)?;

    let second = FileRow.init(alloc, FileId{ raw: 2 });
    errdefer second.~init();
    second.exports.append(ModuleExport{ name: "a", binding: varBinding(2, 1) })?;
    second.exports.append(ModuleExport{ name: "b", binding: nsBinding(0) })?;
    second.exports.append(ModuleExport{ name: "c", binding: varBinding(2, 3) })?;
    graph.rows.append(move second)?;

    std.testing.expect(graph.findExport(fileModule(0), "a").eql(.{ .found = varBinding(0, 1) }))?;
    std.testing.expect(graph.findExport(fileModule(0), "b").eql(.absent))?;
    std.testing.expect(graph.findExport(fileModule(0), "c").eql(.{ .found = varBinding(0, 2) }))?;
    std.testing.expect(graph.findExport(fileModule(2), "a").eql(.{ .found = varBinding(2, 1) }))?;
    std.testing.expect(graph.findExport(fileModule(2), "b").eql(.{ .found = nsBinding(0) }))?;
    std.testing.expect(graph.findExport(fileModule(2), "c").eql(.{ .found = varBinding(2, 3) }))?;

    let dyn_graph = ModuleGraph.init(alloc, 2)?;
    defer dyn_graph.~init();
    let dyn_row = FileRow.init(alloc, FileId{ raw: 0 });
    errdefer dyn_row.~init();
    dyn_row.has_dynamic_names = true;
    dyn_row.exports.append(ModuleExport{ name: "a", binding: varBinding(1, 1), origin: .{ .star = true } })?;
    dyn_row.exports.append(ModuleExport{ name: "b", binding: varBinding(1, 2), origin: .{ .star = false } })?;
    dyn_row.exports.append(ModuleExport{ name: "\xf0\x9f\x98\x80", binding: varBinding(0, 1) })?;
    dyn_row.exports.append(ModuleExport{ name: "\xef\xbd\x9e", binding: varBinding(0, 2) })?;
    dyn_graph.rows.append(move dyn_row)?;

    let esm_row = FileRow.init(alloc, FileId{ raw: 1 });
    errdefer esm_row.~init();
    esm_row.exports.append(ModuleExport{ name: "__esModule", binding: varBinding(1, 0) })?;
    dyn_graph.rows.append(move esm_row)?;

    std.testing.expect(dyn_graph.findExport(fileModule(0), "a").eql(.unknown))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "b").eql(.{ .found = varBinding(1, 2) }))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "z").eql(.unknown))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "default").eql(.absent))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "__esModule").eql(.unknown))?;
    std.testing.expect(dyn_graph.findExport(fileModule(1), "__esModule").eql(.{ .found = varBinding(1, 0) }))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "\xf0\x9f\x98\x80").eql(.{ .found = varBinding(0, 1) }))?;
    std.testing.expect(dyn_graph.findExport(fileModule(0), "\xef\xbd\x9e").eql(.{ .found = varBinding(0, 2) }))?;
}

pub fn testExternalKindsAndSiteAnswersAndCandidates()! {
    const alloc = std.testing.allocator;
    let graph = ModuleGraph.init(alloc, 3)?;
    defer graph.~init();

    const rt_ref: ModuleRef = .{ .runtime = .node_fs };
    const ext0a: ModuleRef = .{ .external = .{ .importer = FileId{ raw: 0 }, .specifier = "a" } };
    const ext0b: ModuleRef = .{ .external = .{ .importer = FileId{ raw: 0 }, .specifier = "b" } };
    const ext1a: ModuleRef = .{ .external = .{ .importer = FileId{ raw: 1 }, .specifier = "a" } };
    const ext1b: ModuleRef = .{ .external = .{ .importer = FileId{ raw: 1 }, .specifier = "b" } };

    graph.other_modules.append(rt_ref)?;
    graph.other_modules.append(ext0a)?;
    graph.external_kinds.append(ExternalKindEntry{ importer: FileId{ raw: 1 }, specifier: "a", kind: .uncompiled_code })?;
    graph.external_kinds.append(ExternalKindEntry{ importer: FileId{ raw: 0 }, specifier: "b", kind: .uncompiled_code })?;
    graph.external_kinds.append(ExternalKindEntry{ importer: FileId{ raw: 0 }, specifier: "a", kind: .host_value })?;

    std.testing.expect(graph.interop(rt_ref).eql(Interop.RUNTIME))?;
    std.testing.expect(graph.findExport(rt_ref, "x").eql(.unknown))?;
    std.testing.expect(graph.findExport(ext0a, "x").eql(.unknown))?;
    std.testing.expectEqual(@as(ExternalKind?, .host_value), graph.externalKind(ext0a))?;
    std.testing.expectEqual(@as(ExternalKind?, .uncompiled_code), graph.externalKind(ext0b))?;
    std.testing.expectEqual(@as(ExternalKind?, .uncompiled_code), graph.externalKind(ext1a))?;
    std.testing.expectEqual(@as(ExternalKind?, null), graph.externalKind(ext1b))?;
    std.testing.expect(graph.interop(ext0a).eql(Interop.ofExternal(.host_value)))?;
    std.testing.expect(graph.interop(ext1a).eql(Interop.ofExternal(.uncompiled_code)))?;

    let row0 = FileRow.init(alloc, FileId{ raw: 0 });
    errdefer row0.~init();
    const s_req: ImportSiteKind = .{ .require_call = ExprId{ raw: 9 } };
    const s_erased: ImportSiteKind = .{ .import_stmt = ImportId{ raw: 1 } };
    const s_imp: ImportSiteKind = .{ .import_stmt = ImportId{ raw: 0 } };
    const s_call: ImportSiteKind = .{ .import_call = ExprId{ raw: 4 } };
    const s_cand: ImportSiteKind = .{ .import_call = ExprId{ raw: 1 } };
    row0.spellings.append(SpelledModule{ spelling: 1, module: fileModule(1) })?;
    row0.spellings.append(SpelledModule{ spelling: 2, module: fileModule(2) })?;
    row0.sites.append(SiteEntry{ site: s_req, answer: .all_modules })?;
    row0.sites.append(SiteEntry{ site: s_erased, answer: .erased })?;
    row0.sites.append(SiteEntry{ site: s_imp, answer: .{ .module = fileModule(1) } })?;
    row0.sites.append(SiteEntry{ site: s_call, answer: .{ .failed = 0 } })?;
    row0.sites.append(SiteEntry{ site: s_cand, answer: .{ .candidates = .{ .start = 0, .end = 1 } } })?;
    graph.rows.append(move row0)?;

    const ans_req = graph.siteAnswer(FileId{ raw: 0 }, s_req)?;
    std.testing.expect(ans_req == .computed_all)?;
    const ans_erased = graph.siteAnswer(FileId{ raw: 0 }, s_erased)?;
    std.testing.expect(ans_erased == .erased)?;
    const ans_cand = graph.siteAnswer(FileId{ raw: 0 }, s_cand)?;
    switch (ans_cand) {
        .computed_modules => |mods| {
            std.testing.expectEqual(@as(usize, 1), mods.len)?;
            std.testing.expect(mods[0].eql(SpelledModule{ spelling: 1, module: fileModule(1) }))?;
        },
        else => return error.UnexpectedSiteAnswer,
    }
    const dead_site: ImportSiteKind = .{ .require_call = ExprId{ raw: 99 } };
    std.testing.expectError(error.NoLiveImportSite, graph.siteAnswer(FileId{ raw: 0 }, dead_site))?;
}

pub fn testMemberJsxFlagsMocksComputedNamesDataAndFailures()! {
    const alloc = std.testing.allocator;
    let graph = ModuleGraph.init(alloc, 5)?;
    defer graph.~init();

    let importer = FileRow.init(alloc, FileId{ raw: 0 });
    errdefer importer.~init();
    const synth_bind: ImportBinding = .{ .synthetic = 0 };
    importer.members.append(MemberEntry{ expr: ExprId{ raw: 3 }, binding: synth_bind, target_module: fileModule(1), request_kind: .import_req })?;
    importer.members.append(MemberEntry{ expr: ExprId{ raw: 7 }, binding: synth_bind, target_module: fileModule(1), request_kind: .require_req })?;
    importer.jsx.append(JsxEntry{ kind: .jsx_dev, binding: .{ .variable = Sym{ file: FileId{ raw: 1 }, id: SymbolId{ raw: 0 } } } })?;
    importer.jsx.append(JsxEntry{ kind: .fragment, binding: .{ .variable = Sym{ file: FileId{ raw: 1 }, id: SymbolId{ raw: 1 } } } })?;
    importer.imports.append(ImportSymbolEntry{ symbol: SymbolId{ raw: 4 }, binding: .unused })?;
    graph.rows.append(move importer)?;

    let cjs_exporter = FileRow.init(alloc, FileId{ raw: 1 });
    errdefer cjs_exporter.~init();
    cjs_exporter.interop = Interop{ kind: .common_js, require_result: .namespace };
    cjs_exporter.is_library = true;
    cjs_exporter.has_dynamic_names = true;
    cjs_exporter.has_top_level_await = true;
    cjs_exporter.has_no_side_effects = true;
    cjs_exporter.imports.append(ImportSymbolEntry{ symbol: SymbolId{ raw: 4 }, binding: .unbound })?;
    graph.rows.append(move cjs_exporter)?;

    let data_row = FileRow.init(alloc, FileId{ raw: 2 });
    errdefer data_row.~init();
    data_row.interop = Interop{ kind: .data, require_result: .default_export };
    data_row.exports.append(ModuleExport{ name: "default", binding: varBinding(2, 0) })?;
    data_row.exports.append(ModuleExport{ name: "__esModule", binding: varBinding(2, 1) })?;
    data_row.exports.append(ModuleExport{ name: "type", binding: varBinding(2, 2) })?;
    graph.rows.append(move data_row)?;

    std.testing.expect(graph.memberBinding(FileId{ raw: 0 }, ExprId{ raw: 3 }).?.eql(synth_bind))?;
    std.testing.expect(graph.memberBinding(FileId{ raw: 0 }, ExprId{ raw: 7 }) == null)?;
    std.testing.expect((graph.jsxBinding(FileId{ raw: 0 }, .jsx_dev)?).eql(.{ .variable = Sym{ file: FileId{ raw: 1 }, id: SymbolId{ raw: 0 } } }))?;
    std.testing.expectError(error.UnusedJsxImport, graph.jsxBinding(FileId{ raw: 0 }, .jsx))?;
    std.testing.expect(graph.importBinding(FileId{ raw: 0 }, SymbolId{ raw: 4 }).eql(.unused))?;
    std.testing.expect(graph.importBinding(FileId{ raw: 1 }, SymbolId{ raw: 4 }).eql(.unbound))?;
    std.testing.expect(graph.importBinding(FileId{ raw: 3 }, SymbolId{ raw: 4 }).eql(.local))?;

    graph.mocked_library_modules.append(.node_path)?;
    graph.mocked_library_modules.append(.node_fs)?;
    graph.mocked_library_modules.append(.node_path)?;
    graph.finishMocks();
    const expected_mocks: [2]RuntimeModule = [ .node_fs, .node_path ];
    std.testing.expectEqualSlices(RuntimeModule, expected_mocks[0..], graph.mocked_library_modules.items)?;

    graph.files_that_sites_name.items[0] = true;
    graph.is_code_of_program.items[2] = false;
    graph.is_code_of_program.items[3] = false;
    std.testing.expect(!graph.isFoundByComputedNamesAlone(FileId{ raw: 0 }))?;
    std.testing.expect(graph.isFoundByComputedNamesAlone(FileId{ raw: 1 }))?;
    std.testing.expect(graph.isFoundByComputedNamesAlone(FileId{ raw: 2 }))?;
    std.testing.expect(!graph.isFoundByComputedNamesAlone(FileId{ raw: 4 }))?;

    removeUnreadDataExports(graph.rows.items)?;
    std.testing.expectEqual(@as(usize, 2), graph.rows.items[2].exports.items.len)?;
    std.testing.expectEqual(@as(usize, 1), graph.rows.items[2].unread_exports.items.len)?;
    std.testing.expectEqual(@as(u32, 2), graph.rows.items[2].unread_exports.items[0].raw)?;
    std.testing.expectEqualStrings("type", graph.rows.items[2].names_left_out.items[0])?;

    std.testing.expect(graph.hasRecord(FileId{ raw: 1 }))?;
    std.testing.expect(!graph.hasRecord(FileId{ raw: 4 }))?;
    std.testing.expectError(error.FileWithoutModuleRecord, graph.kind(FileId{ raw: 4 }))?;

    std.testing.expect(!graph.isEveryExportAskedFor(fileModule(1)))?;
    graph.any_module_loads_again = true;
    std.testing.expect(graph.isEveryExportAskedFor(fileModule(1)))?;
}
