// Source: bun-v1.5.0 src/aot/compile/runtime_reach/while_loading.rs | Eco: decouple

pub const FileId = u32;
pub const RuntimeModule = u16;
pub const RuntimeFunction = u16;
pub const ImportSiteKind = u32;

pub union(enum) ModuleRef { File: FileId, Runtime: RuntimeModule }
pub union(enum) RuntimeFileKind { Module: RuntimeModule, Functions, Declarations, Configuration }
pub union(enum) SourceKind { RuntimeModule: RuntimeModule, RuntimeFunctions, TypesOnly }
pub union(enum) CodeResolution { File: []const u8, HostModule: u16, External, Erased, NotFound }
pub union(enum) SiteTarget { Module: ModuleRef, Nothing, AnyModule, OneOf: []const ModuleRef }
pub struct ToldKey { importer: FileId, version: u32, imported: FileId }
pub struct ImportEdge { importer: FileId, imported: FileId }
pub struct KnownRegionEntry { file: FileId, version: u32 }
pub struct ParsedFileEntry { path: []const u8, version: u32, sites: []const ParsedSiteResolution }

pub struct ParsedSiteResolution {
    site: ImportSiteKind,
    resolution: CodeResolution?,
    is_all: bool,
    candidates: []const ModuleRef,
}

pub struct ChosenImport {
    position: u32,
    path: std.array_list.Managed(u8),
    ~init() { _.path.deinit(); }
}

pub struct RuntimeModuleTable {
    paths: []const []const u8,
    kinds: []const RuntimeFileKind?,
    module_paths: []const ([]const u8)?,
    function_paths: []const ([]const u8)?,

    fn file_count(): usize { return _.paths.len; }
    fn path_of(num: u32): []const u8 { return _.paths[num]; }

    fn number_of(path: []const u8): u32? {
        let i: usize = 0;
        while (i < _.paths.len) : (i += 1) {
            if (std.mem.eql(u8, _.paths[i], path)) return @intCast(i);
        }
        return null;
    }

    fn file_kind(num: u32): RuntimeFileKind? {
        if (num >= _.kinds.len) return null;
        return _.kinds[num];
    }

    fn module_path(module: RuntimeModule): ([]const u8)? {
        if (module >= _.module_paths.len) return null;
        return _.module_paths[module];
    }

    fn function_file_path(func: RuntimeFunction): ([]const u8)? {
        if (func >= _.function_paths.len) return null;
        return _.function_paths[func];
    }
}

pub struct KnownRegions {
    entries: std.array_list.Managed(KnownRegionEntry),

    static fn init(allocator: std.mem.Allocator): KnownRegions {
        return KnownRegions{ entries: std.array_list.Managed(KnownRegionEntry).init(allocator) };
    }

    ~init() { _.entries.deinit(); }

    fn forget_files_laid_again(*_, files: *const FilesBeingLoaded) {
        let write_i: usize = 0;
        for (entry of _.entries.items) {
            if (files.version(entry.file) == entry.version) {
                _.entries.items[write_i] = entry;
                write_i += 1;
            }
        }
        _.entries.items.len = write_i;
    }

    fn renumbered(
        allocator: std.mem.Allocator,
        runtime_modules: *const RuntimeModuleTable,
        path_to_file: *const std.StringHashMap(FileId),
    ): KnownRegions! {
        let out = KnownRegions.init(allocator);
        errdefer out.~init();
        for (entry of _.entries.items) {
            const path = runtime_modules.path_of(entry.file);
            if (new_id := path_to_file.get(path)) {
                out.entries.append(KnownRegionEntry{ file: new_id, version: entry.version })?;
            }
        }
        return out;
    }
}

pub struct FilesBeingLoaded {
    runtime_modules: *const RuntimeModuleTable,
    files: []const ParsedFileEntry,
    positions: std.array_list.Managed(u32?),
    code_files: std.array_list.Managed(FileId),

    ~init() {
        _.positions.deinit();
        _.code_files.deinit();
    }

    fn file_count(): usize { return _.positions.items.len; }

    fn parsed(file: FileId): ParsedFileEntry? {
        const pos = _.positions.items[file] ?? return null;
        return _.files[pos];
    }

    fn file_at(path: []const u8): FileId? { return _.runtime_modules.number_of(path); }
    fn kind_of(file: FileId): RuntimeFileKind? { return _.runtime_modules.file_kind(file); }

    fn module_of_resolution(resolution: CodeResolution): ModuleRef? {
        return switch (resolution) {
            .File => |p| if (f := _.file_at(p)) ModuleRef{ File: f } else null,
            .HostModule => |id| ModuleRef{ Runtime: id },
            .External, .Erased, .NotFound => null,
        };
    }

    fn version(file: FileId): u32 {
        if (p := _.parsed(file)) return p.version;
        return 0;
    }

    fn kind(file: FileId): SourceKind {
        const k = _.kind_of(file) ?? return .TypesOnly;
        return switch (k) {
            .Module => |m| SourceKind{ RuntimeModule: m },
            .Functions => .RuntimeFunctions,
            .Declarations, .Configuration => .TypesOnly,
        };
    }

    fn find_site_target(file: FileId, site: ImportSiteKind): SiteTarget? {
        const p = _.parsed(file) ?? return null;
        for (entry of p.sites) {
            if (entry.site != site) continue;
            if (entry.is_all) return .AnyModule;
            if (res := entry.resolution) {
                if (m := _.module_of_resolution(res)) return SiteTarget{ Module: m };
                return .Nothing;
            }
            return SiteTarget{ OneOf: entry.candidates };
        }
        return null;
    }

    fn find_module_file(module: RuntimeModule): FileId? {
        const p = _.runtime_modules.module_path(module) ?? return null;
        return _.file_at(p);
    }

    fn runtime_module(file: FileId): RuntimeModule? {
        const k = _.kind_of(file) ?? return null;
        return switch (k) { .Module => |m| m, else => null };
    }
}

pub struct ReachWhileLoading {
    known: KnownRegions,
    told: std.AutoHashMap(ToldKey, void),
    function_files: std.AutoHashMap(RuntimeFunction, FileId?),

    static fn init(allocator: std.mem.Allocator): ReachWhileLoading {
        return ReachWhileLoading{
            known: KnownRegions.init(allocator),
            told: std.AutoHashMap(ToldKey, void).init(allocator),
            function_files: std.AutoHashMap(RuntimeFunction, FileId?).init(allocator),
        };
    }

    ~init() {
        _.known.~init();
        _.told.deinit();
        _.function_files.deinit();
    }

    fn take_known_regions(
        *_,
        allocator: std.mem.Allocator,
        runtime_modules: *const RuntimeModuleTable,
        path_to_file: *const std.StringHashMap(FileId),
    ): KnownRegions! {
        const result = _.known.renumbered(allocator, runtime_modules, path_to_file)?;
        _.known.entries.clearRetainingCapacity();
        _.told.clearRetainingCapacity();
        return result;
    }

    fn find_function_file(*_, runtime_modules: *const RuntimeModuleTable, func: RuntimeFunction): (FileId?)! {
        const gop = _.function_files.getOrPut(func)?;
        if (!gop.found_existing) {
            if (p := runtime_modules.function_file_path(func)) {
                gop.value_ptr.* = runtime_modules.number_of(p);
            } else {
                gop.value_ptr.* = null;
            }
        }
        return gop.value_ptr.*;
    }

    fn choose_imports(
        *_,
        allocator: std.mem.Allocator,
        runtime_modules: *const RuntimeModuleTable,
        files: []const ParsedFileEntry,
        discovered_imports: []const ImportEdge,
    ): (std.array_list.Managed(ChosenImport))! {
        let out = std.array_list.Managed(ChosenImport).init(allocator);
        if (files.len == 0) return out;
        errdefer {
            for (*item of out.items) item.~init();
            out.deinit();
        }
        let positions = std.array_list.Managed(u32?).init(allocator);
        errdefer positions.deinit();
        positions.appendNTimes(null, runtime_modules.file_count())?;
        let pos: usize = 0;
        while (pos < files.len) : (pos += 1) {
            if (num := runtime_modules.number_of(files[pos].path)) positions.items[num] = @intCast(pos);
        }
        let code_files = std.array_list.Managed(FileId).init(allocator);
        errdefer code_files.deinit();
        let num: usize = 0;
        while (num < positions.items.len) : (num += 1) {
            if (positions.items[num] != null) code_files.append(@intCast(num))?;
        }
        const library = FilesBeingLoaded{
            runtime_modules: runtime_modules,
            files: files,
            positions: move positions,
            code_files: move code_files,
        };
        defer library.~init();
        _.known.forget_files_laid_again(&library);
        for (edge of discovered_imports) {
            const key = ToldKey{ importer: edge.importer, version: library.version(edge.importer), imported: edge.imported };
            const gop = _.told.getOrPut(key)?;
            if (gop.found_existing) continue;
            const imp_pos = library.positions.items[edge.importer] ?? continue;
            let copied = std.array_list.Managed(u8).init(allocator);
            errdefer copied.deinit();
            copied.appendSlice(runtime_modules.path_of(edge.imported))?;
            out.append(ChosenImport{ position: imp_pos, path: move copied })?;
        }
        return out;
    }
}
