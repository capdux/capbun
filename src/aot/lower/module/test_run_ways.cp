// Source: bun-v1.5.0 src/aot/lower/module/test_run_ways.rs | Eco: decouple
pub const FileId = u32;
pub const Atom = u32;
pub const BlockId = u32;
pub const ValueId = u32;
pub const VariableId = u32;
pub const ModuleId = u32;
pub const SyntheticExportId = u32;
pub const KNOWN_DEFAULT_ATOM: Atom = 1;
pub struct Sym {
    file: FileId,
    index: u32,
    fn eql(other: Sym): bool { return _.file == other.file && _.index == other.index; }
}
pub const RuntimeModule = enum(u8) {
    node_path = 0,
    node_fs = 1,
    node_buffer = 2,
    node_os = 3,
    bun_test = 4,
};
pub const ImportPhase = enum(u8) {
    evaluation = 0,
    defer_phase = 1,
};
pub const ModuleKind = enum(u8) {
    source_text = 0,
    commonjs = 1,
    data = 2,
    runtime = 3,
    runtime_source = 4,
};
pub const ModuleRef = union(enum) {
    file: FileId,
    runtime: RuntimeModule,
    external: u32,
    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .file f => switch (other) { .file o => f == o, else => false, },
            .runtime r => switch (other) { .runtime o => r == o, else => false, },
            .external e => switch (other) { .external o => e == o, else => false, },
        };
    }
};
pub const BoundBy = enum(u8) {
    statement = 0,
    call = 1,
};
pub const AskedBy = enum(u8) {
    statement = 0,
    name = 1,
    star = 2,
};
pub const NamespaceAsked = union(enum) {
    as_imported: void,
    behind_its_mock: void,
    /// Of a built-in module, through a star of this file.
    through_star_of: FileId,
    fn isBehindItsMock(): bool {
        return switch (_) { .behind_its_mock => true, else => false, };
    }
};
pub struct StationStep {
    file: FileId,
    name: Atom,
    asked_by: AskedBy,
    asked_from: FileId?,
    behind: usize,
    /// The stars of the file lead back to a file that asks it.
    is_on_cycle: bool,
}
pub struct ModuleWithoutTableStep { module: ModuleRef, name: Atom, asked: NamespaceAsked, }
pub struct FileItselfStep { file: FileId, name: Atom, ends_way: bool, }
pub struct OtherDeclarationStep { file: FileId, name: Atom, }
pub const Step = union(enum) {
    station: StationStep,
    module_without_table: ModuleWithoutTableStep,
    file_itself: FileItselfStep,
    declaration: void,
    /// A declaration that the import is not bound to.
    other_declaration: OtherDeclarationStep,
};
pub const ExportOrigin = enum(u8) {
    own = 0,
    star = 1,
};
pub struct IndirectBinding { module: ModuleRef, name: Atom, }
pub const ExportBinding = union(enum) {
    variable: Sym,
    indirect: IndirectBinding,
    synthetic: SyntheticExportId,
    namespace: ModuleRef,
};
pub struct ModuleExport { name: Atom, binding: ExportBinding, origin: ExportOrigin, }
pub struct SyntheticExport { module: ModuleRef, name: Atom, }
pub struct ModuleRequest {
    target: ModuleRef,
    is_star: bool,
    is_dynamic_star: bool,
    fn isStarExport(): bool { return _.is_star; }
    fn isDynamicStarExport(): bool { return _.is_dynamic_star; }
}
pub const ImportBinding = union(enum) {
    variable: Sym,
    synthetic: SyntheticExportId,
    exports_obj: ModuleRef,
    namespace_read: IndirectBinding,
    other: void,
};
pub struct FileAtomPair {
    file: FileId,
    name: Atom,
    fn eql(other: FileAtomPair): bool { return _.file == other.file && _.name == other.name; }
}
pub struct HandedOnEntry { name: Atom, target: ModuleRef, target_name: Atom, }
pub struct FileGraphData {
    kind: ModuleKind = .source_text,
    is_library: bool = false,
    is_left_out: bool = false,
    holds_mock_in_variable: bool = false,
    reaches_mock: bool = false,
    has_instances: bool = false,
    has_export_table: bool = true,
    has_mock_names_list: bool = false,
    facade_file: FileId? = null,
    mock_names: std.array_list.Managed(Atom),
    exports: std.array_list.Managed(ModuleExport),
    handed_on: std.array_list.Managed(HandedOnEntry),
    names_from_stars: std.array_list.Managed(Atom),
    files_named_by_stars: std.array_list.Managed(FileId),
    requests: std.array_list.Managed(ModuleRequest),
    mock_fields: std.array_list.Managed(RuntimeModule),
    static fn init(allocator: std.mem.Allocator): FileGraphData {
        return FileGraphData{
            mock_names: std.array_list.Managed(Atom).init(allocator),
            exports: std.array_list.Managed(ModuleExport).init(allocator),
            handed_on: std.array_list.Managed(HandedOnEntry).init(allocator),
            names_from_stars: std.array_list.Managed(Atom).init(allocator),
            files_named_by_stars: std.array_list.Managed(FileId).init(allocator),
            requests: std.array_list.Managed(ModuleRequest).init(allocator),
            mock_fields: std.array_list.Managed(RuntimeModule).init(allocator),
        };
    }
    ~init() {
        _.mock_names.deinit();
        _.exports.deinit();
        _.handed_on.deinit();
        _.names_from_stars.deinit();
        _.files_named_by_stars.deinit();
        _.requests.deinit();
        _.mock_fields.deinit();
    }
}
pub struct ModuleGraph {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(FileGraphData),
    synthetic_exports: std.array_list.Managed(SyntheticExport),
    spy_installed_names: std.array_list.Managed(Atom),
    mocked_runtime_modules: std.array_list.Managed(RuntimeModule),
    static fn init(allocator: std.mem.Allocator): ModuleGraph {
        return ModuleGraph{
            allocator: allocator,
            files: std.array_list.Managed(FileGraphData).init(allocator),
            synthetic_exports: std.array_list.Managed(SyntheticExport).init(allocator),
            spy_installed_names: std.array_list.Managed(Atom).init(allocator),
            mocked_runtime_modules: std.array_list.Managed(RuntimeModule).init(allocator),
        };
    }
    ~init() {
        for (*f of _.files.items) { f.~init(); }
        _.files.deinit();
        _.synthetic_exports.deinit();
        _.spy_installed_names.deinit();
        _.mocked_runtime_modules.deinit();
    }
    fn addFile(*_): FileId! {
        const id: FileId = @as(FileId, @intCast(_.files.items.len));
        _.files.append(FileGraphData.init(_.allocator))?;
        return id;
    }
    fn kind(file: FileId): ModuleKind { return _.files.items[file].kind; }
    fn isLibrary(file: FileId): bool { return _.files.items[file].is_library; }
    fn isLeftOut(module: ModuleRef): bool {
        return switch (module) { .file f => _.files.items[f].is_left_out, else => false, };
    }
    fn holdsMockInVariable(file: FileId): bool { return _.files.items[file].holds_mock_in_variable; }
    fn reachesMock(file: FileId): bool { return _.files.items[file].reaches_mock; }
    fn hasInstances(file: FileId): bool { return _.files.items[file].has_instances; }
    fn hasExportTable(module: ModuleRef): bool {
        return switch (module) { .file f => _.files.items[f].has_export_table, else => false, };
    }
    fn namesOfMocks(file: FileId): ([]const Atom)? {
        const f = _.files.items[file];
        if (!f.has_mock_names_list) return null;
        return f.mock_names.items;
    }
    fn isInstalledBySpy(name: Atom): bool {
        for (n of _.spy_installed_names.items) { if (n == name) return true; }
        return false;
    }
    fn isNamedByMock(module: ModuleRef): bool {
        return switch (module) {
            .runtime r => {
                for (m of _.mocked_runtime_modules.items) { if (m == r) return true; }
                return false;
            },
            .file f => _.files.items[f].holds_mock_in_variable,
            else => false,
        };
    }
    fn exports(file: FileId): []const ModuleExport { return _.files.items[file].exports.items; }
    fn requests(file: FileId): []const ModuleRequest { return _.files.items[file].requests.items; }
    fn namesHandedOn(file: FileId): []const HandedOnEntry { return _.files.items[file].handed_on.items; }
    fn namesFromStars(file: FileId): []const Atom { return _.files.items[file].names_from_stars.items; }
    fn filesNamedByStars(file: FileId): []const FileId { return _.files.items[file].files_named_by_stars.items; }
    fn syntheticExport(id: SyntheticExportId): SyntheticExport { return _.synthetic_exports.items[id]; }
    fn facade(module: ModuleRef): ModuleRef? {
        return switch (module) {
            .file f => if (fac := _.files.items[f].facade_file) ModuleRef{ .file = fac } else null,
            else => null,
        };
    }
    fn hasMockField(holder: FileId, module: ModuleRef): bool {
        return switch (module) {
            .runtime r => {
                for (f of _.files.items[holder].mock_fields.items) { if (f == r) return true; }
                return false;
            },
            else => false,
        };
    }
    fn findWhatHandsOnNames(file: FileId, name: Atom): IndirectBinding? {
        for (entry of _.files.items[file].handed_on.items) {
            if (entry.name == name) {
                return IndirectBinding{ module: entry.target, name: entry.target_name };
            }
        }
        return null;
    }
    fn isBroughtByStar(file: FileId, name: Atom): bool {
        for (n of _.files.items[file].names_from_stars.items) { if (n == name) return true; }
        return false;
    }
}
fn sliceContainsAtom(slice: []const Atom, needle: Atom): bool {
    for (item of slice) { if (item == needle) return true; }
    return false;
}
/// Whether the file or one of its mocks may have the name.
fn mayHaveName(modules: ModuleGraph, file: FileId, name: Atom): bool {
    const of_mocks = modules.namesOfMocks(file) ?? return true;
    if (modules.kind(file) == .commonjs) return true;
    for (req of modules.requests(file)) { if (req.isDynamicStarExport()) return true; }
    if (sliceContainsAtom(of_mocks, name)) return true;
    if (modules.isInstalledBySpy(name)) return true;
    for (exp of modules.exports(file)) { if (exp.name == name) return true; }
    for (ho of modules.namesHandedOn(file)) { if (ho.name == name) return true; }
    if (sliceContainsAtom(modules.namesFromStars(file), name)) return true;
    return false;
}
pub struct NamePlacesBucket {
    name: Atom,
    places: std.array_list.Managed(u32),
    static fn init(allocator: std.mem.Allocator, name: Atom): NamePlacesBucket {
        return NamePlacesBucket{ name: name, places: std.array_list.Managed(u32).init(allocator), };
    }
    ~init() { _.places.deinit(); }
}
pub struct PlacesOfStars {
    allocator: std.mem.Allocator,
    asked_for_every_name: std.array_list.Managed(u32),
    mocked: std.array_list.Managed(u32),
    asked_for_name: std.array_list.Managed(NamePlacesBucket),
    static fn init(allocator: std.mem.Allocator): PlacesOfStars {
        return PlacesOfStars{
            allocator: allocator,
            asked_for_every_name: std.array_list.Managed(u32).init(allocator),
            mocked: std.array_list.Managed(u32).init(allocator),
            asked_for_name: std.array_list.Managed(NamePlacesBucket).init(allocator),
        };
    }
    ~init() {
        _.asked_for_every_name.deinit();
        _.mocked.deinit();
        for (*b of _.asked_for_name.items) { b.~init(); }
        _.asked_for_name.deinit();
    }
    fn recordPlaceForName(*_, name: Atom, place: u32)! {
        for (*b of _.asked_for_name.items) {
            if (b.name == name) {
                if (b.places.items.len == 0 || b.places.items[b.places.items.len - 1] != place) { b.places.append(place)?; }
                return;
            }
        }
        let bucket = NamePlacesBucket.init(_.allocator, name);
        errdefer bucket.~init();
        bucket.places.append(place)?;
        _.asked_for_name.append(bucket)?;
    }
    fn add(*_, modules: ModuleGraph, place: u32, target: ModuleRef)! {
        const next: FileId = switch (target) {
            .file f => f,
            else => {
                _.asked_for_every_name.append(place)?;
                return;
            },
        };
        let has_dyn = false;
        for (req of modules.requests(next)) {
            if (req.isDynamicStarExport()) {
                has_dyn = true;
                break;
            }
        }
        if ((modules.holdsMockInVariable(next) && modules.namesOfMocks(next) == null) ||
            modules.kind(next) == .commonjs ||
            has_dyn)
        { _.asked_for_every_name.append(place)?; return; }
        if (modules.holdsMockInVariable(next)) { _.mocked.append(place)?; }
        for (exp of modules.exports(next)) { _.recordPlaceForName(exp.name, place)?; }
        for (ho of modules.namesHandedOn(next)) { _.recordPlaceForName(ho.name, place)?; }
        for (ns of modules.namesFromStars(next)) { _.recordPlaceForName(ns, place)?; }
        if (of_mocks := modules.namesOfMocks(next)) {
            for (mn of of_mocks) { _.recordPlaceForName(mn, place)?; }
        }
    }
    fn of(allocator: std.mem.Allocator, modules: ModuleGraph, name: Atom): std.array_list.Managed(u32)! {
        let places = std.array_list.Managed(u32).init(allocator);
        errdefer places.deinit();
        for (p of _.asked_for_every_name.items) { places.append(p)?; }
        for (b of _.asked_for_name.items) {
            if (b.name == name) {
                for (p of b.places.items) places.append(p)?;
                break;
            }
        }
        if (modules.isInstalledBySpy(name)) { for (p of _.mocked.items) places.append(p)?; }
        // Sort ascending and deduplicate.
        let i: usize = 1;
        while (i < places.items.len) : (i += 1) {
            const key = places.items[i];
            let j: usize = i;
            while (j > 0 && places.items[j - 1] > key) : (j -= 1) { places.items[j] = places.items[j - 1]; }
            places.items[j] = key;
        }
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < places.items.len) : (read_idx += 1) {
            if (write_idx == 0 || places.items[write_idx - 1] != places.items[read_idx]) {
                places.items[write_idx] = places.items[read_idx];
                write_idx += 1;
            }
        }
        places.shrinkRetainingCapacity(write_idx);
        return places;
    }
}
pub struct StarsThatBring {
    file: FileId,
    has_dynamic_star: bool,
    places: PlacesOfStars,
    static fn init(allocator: std.mem.Allocator, file: FileId, has_dynamic_star: bool): StarsThatBring {
        return StarsThatBring{ file: file, has_dynamic_star: has_dynamic_star, places: PlacesOfStars.init(allocator), };
    }
    ~init() { _.places.~init(); }
}
pub struct StarsAsWritten {
    file: FileId,
    stars: std.array_list.Managed(ModuleRequest),
    places: PlacesOfStars,
    static fn init(allocator: std.mem.Allocator, file: FileId): StarsAsWritten {
        return StarsAsWritten{ file: file, stars: std.array_list.Managed(ModuleRequest).init(allocator), places: PlacesOfStars.init(allocator), };
    }
    ~init() {
        _.stars.deinit();
        _.places.~init();
    }
}
pub struct WriterCacheEntry { asked: FileAtomPair, station: FileAtomPair, writer: FileId, }
pub struct KeptBetweenWays {
    allocator: std.mem.Allocator,
    stars_that_bring: std.array_list.Managed(StarsThatBring),
    stars_as_written: std.array_list.Managed(StarsAsWritten),
    writers: std.array_list.Managed(WriterCacheEntry),
    static fn init(allocator: std.mem.Allocator): KeptBetweenWays {
        return KeptBetweenWays{
            allocator: allocator,
            stars_that_bring: std.array_list.Managed(StarsThatBring).init(allocator),
            stars_as_written: std.array_list.Managed(StarsAsWritten).init(allocator),
            writers: std.array_list.Managed(WriterCacheEntry).init(allocator),
        };
    }
    ~init() {
        for (*s of _.stars_that_bring.items) s.~init();
        _.stars_that_bring.deinit();
        for (*s of _.stars_as_written.items) s.~init();
        _.stars_as_written.deinit();
        _.writers.deinit();
    }
    fn findListed(modules: ModuleGraph, file: FileId, name: Atom): ModuleExport? {
        for (exp of modules.exports(file)) { if (exp.name == name) return exp; }
        return null;
    }
    fn findDeclared(modules: ModuleGraph, symbol: Sym, name: Atom): ModuleExport? {
        let first_match: ModuleExport? = null;
        for (exp of modules.exports(symbol.file)) {
            switch (exp.binding) {
                .variable declared => {
                    if (declared.eql(symbol)) {
                        if (exp.name == name) return exp;
                        if (first_match == null) first_match = exp;
                    }
                },
                else => {},
            }
        }
        return first_match;
    }
    fn lookupWriter(file: FileId, name: Atom, sought: FileAtomPair): FileId? {
        for (entry of _.writers.items) {
            if (entry.asked.file == file && entry.asked.name == name && entry.station.eql(sought)) { return entry.writer; }
        }
        return null;
    }
    fn recordWriter(*_, asked: FileAtomPair, station: FileAtomPair, writer: FileId)! {
        for (*entry of _.writers.items) {
            if (entry.asked.eql(asked)) {
                entry.station = station;
                entry.writer = writer;
                return;
            }
        }
        _.writers.append(WriterCacheEntry{ asked: asked, station: station, writer: writer })?;
    }
    fn ensureStarsThatBring(*_, modules: ModuleGraph, file: FileId): usize! {
        let i: usize = 0;
        while (i < _.stars_that_bring.items.len) : (i += 1) { if (_.stars_that_bring.items[i].file == file) return i; }
        let has_dyn = false;
        for (req of modules.requests(file)) {
            if (req.isDynamicStarExport()) {
                has_dyn = true;
                break;
            }
        }
        let entry = StarsThatBring.init(_.allocator, file, has_dyn);
        errdefer entry.~init();
        let place: u32 = 0;
        for (next of modules.filesNamedByStars(file)) {
            entry.places.add(modules, place, ModuleRef{ .file = next })?;
            place += 1;
        }
        const idx = _.stars_that_bring.items.len;
        _.stars_that_bring.append(entry)?;
        return idx;
    }
    fn findStarsAsWritten(*_, allocator: std.mem.Allocator, modules: ModuleGraph, file: FileId, name: Atom): std.array_list.Managed(ModuleRequest)! {
        let found_idx: usize? = null;
        let i: usize = 0;
        while (i < _.stars_as_written.items.len) : (i += 1) {
            if (_.stars_as_written.items[i].file == file) {
                found_idx = i;
                break;
            }
        }
        let idx: usize = 0;
        if (fi := found_idx) {
            idx = fi;
        } else {
            let entry = StarsAsWritten.init(_.allocator, file);
            errdefer entry.~init();
            let place: u32 = 0;
            for (req of modules.requests(file)) {
                if (req.isStarExport()) {
                    entry.stars.append(req)?;
                    entry.places.add(modules, place, req.target)?;
                    place += 1;
                }
            }
            idx = _.stars_as_written.items.len;
            _.stars_as_written.append(entry)?;
        }
        let places = _.stars_as_written.items[idx].places.of(allocator, modules, name)?;
        defer places.deinit();
        let result = std.array_list.Managed(ModuleRequest).init(allocator);
        errdefer result.deinit();
        for (p of places.items) { result.append(_.stars_as_written.items[idx].stars.items[p])?; }
        return result;
    }
}
/// One request for a name. The importer is kept only for a file that is left out.
pub struct RequestKey {
    file: FileId,
    name: Atom,
    asked_by: AskedBy,
    importer: FileId?,
    fn eql(other: RequestKey): bool {
        if (_.file != other.file || _.name != other.name || _.asked_by != other.asked_by) return false;
        if (a := _.importer) {
            if (b := other.importer) return a == b;
            return false;
        }
        return other.importer == null;
    }
}
/// The result of a request, valid wherever the innermost station that enclosed the request encloses the next one too.
pub struct CachedAnswer { request: RequestKey, is_found: bool, enclosing_station: usize?, }
pub struct EmittedFileEntry { key: FileAtomPair, has_inner_station: bool, is_found: bool, }
pub const SearchMode = enum(u8) {
    for_declaration = 0,
    for_writer = 1,
    found_writer = 2,
};
pub struct WayToDeclaration {
    allocator: std.mem.Allocator,
    mode: SearchMode,
    asking_file: FileId?,
    declared_in: FileId?,
    sought_station: FileAtomPair,
    found_writer_way: std.array_list.Managed(FileAtomPair),
    steps: std.array_list.Managed(Step),
    path: std.array_list.Managed(FileAtomPair),
    answers: std.array_list.Managed(CachedAnswer),
    rings_met: usize = 0,
    outermost_ring: usize = std.math.maxInt(usize),
    stations_on_path: std.array_list.Managed(usize),
    emitted_files: std.array_list.Managed(EmittedFileEntry),
    count_of_stations: usize = 0,
    static fn initForDeclaration(allocator: std.mem.Allocator, asking_file: FileId?, declared_in: FileId?): WayToDeclaration {
        return WayToDeclaration{
            allocator: allocator,
            mode: .for_declaration,
            asking_file: asking_file,
            declared_in: declared_in,
            sought_station: FileAtomPair{ file: 0, name: 0 },
            found_writer_way: std.array_list.Managed(FileAtomPair).init(allocator),
            steps: std.array_list.Managed(Step).init(allocator),
            path: std.array_list.Managed(FileAtomPair).init(allocator),
            answers: std.array_list.Managed(CachedAnswer).init(allocator),
            stations_on_path: std.array_list.Managed(usize).init(allocator),
            emitted_files: std.array_list.Managed(EmittedFileEntry).init(allocator),
        };
    }
    static fn initForWriter(allocator: std.mem.Allocator, station: FileAtomPair): WayToDeclaration {
        return WayToDeclaration{
            allocator: allocator,
            mode: .for_writer,
            asking_file: null,
            declared_in: null,
            sought_station: station,
            found_writer_way: std.array_list.Managed(FileAtomPair).init(allocator),
            steps: std.array_list.Managed(Step).init(allocator),
            path: std.array_list.Managed(FileAtomPair).init(allocator),
            answers: std.array_list.Managed(CachedAnswer).init(allocator),
            stations_on_path: std.array_list.Managed(usize).init(allocator),
            emitted_files: std.array_list.Managed(EmittedFileEntry).init(allocator),
        };
    }
    ~init() {
        _.found_writer_way.deinit();
        _.steps.deinit();
        _.path.deinit();
        _.answers.deinit();
        _.stations_on_path.deinit();
        _.emitted_files.deinit();
    }
    fn askingFile(): FileId? {
        if (_.mode == .for_declaration) return _.asking_file;
        return null;
    }
    fn declaredIn(): FileId? {
        if (_.mode == .for_declaration) return _.declared_in;
        return null;
    }
    /// The innermost file on the path that is not left out.
    fn lastFileOnPath(modules: ModuleGraph): FileId? {
        let i: usize = _.path.items.len;
        while (i > 0) {
            i -= 1;
            const file = _.path.items[i].file;
            if (!modules.isLeftOut(ModuleRef{ .file = file })) return file;
        }
        return null;
    }
    fn positionOnPath(file: FileId, name: Atom): usize? {
        let i: usize = 0;
        while (i < _.path.items.len) : (i += 1) { if (_.path.items[i].file == file && _.path.items[i].name == name) return i; }
        return null;
    }
    fn findAnswer(request: RequestKey): bool? {
        for (entry of _.answers.items) {
            if (entry.request.eql(request)) {
                if (enc := entry.enclosing_station) {
                    let on_path = false;
                    for (st of _.stations_on_path.items) {
                        if (st == enc) {
                            on_path = true;
                            break;
                        }
                    }
                    if (!on_path) return null;
                }
                return entry.is_found;
            }
        }
        return null;
    }
    fn storeAnswer(*_, request: RequestKey, is_found: bool, enclosing_station: usize?)! {
        for (*entry of _.answers.items) {
            if (entry.request.eql(request)) {
                entry.is_found = is_found;
                entry.enclosing_station = enclosing_station;
                return;
            }
        }
        _.answers.append(CachedAnswer{ request: request, is_found: is_found, enclosing_station: enclosing_station, })?;
    }
    fn findEmitted(file: FileId, name: Atom): EmittedFileEntry? {
        for (entry of _.emitted_files.items) { if (entry.key.file == file && entry.key.name == name) return entry; }
        return null;
    }
    fn storeEmitted(*_, file: FileId, name: Atom, has_inner_station: bool, is_found: bool)! {
        for (*entry of _.emitted_files.items) {
            if (entry.key.file == file && entry.key.name == name) {
                entry.has_inner_station = has_inner_station;
                entry.is_found = is_found;
                return;
            }
        }
        _.emitted_files.append(EmittedFileEntry{
            key: FileAtomPair{ file: file, name: name },
            has_inner_station: has_inner_station,
            is_found: is_found,
        })?;
    }
    fn findListed(modules: ModuleGraph, file: FileId, name: Atom): ModuleExport? {
        for (exp of modules.exports(file)) { if (exp.name == name) return exp; }
        return null;
    }
    fn findDeclared(modules: ModuleGraph, symbol: Sym, name: Atom): ModuleExport? {
        let first_match: ModuleExport? = null;
        for (exp of modules.exports(symbol.file)) {
            switch (exp.binding) {
                .variable declared => {
                    if (declared.eql(symbol)) {
                        if (exp.name == name) return exp;
                        if (first_match == null) first_match = exp;
                    }
                },
                else => {},
            }
        }
        return first_match;
    }
    fn lacksTable(modules: ModuleGraph, file: FileId, name: Atom): bool {
        return modules.kind(file) == .commonjs &&
            modules.findWhatHandsOnNames(file, name) == null &&
            _.findListed(modules, file, name) == null;
    }
    fn ask(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom, asked_by: AskedBy): bool! {
        if (_.mode == .found_writer) return true;
        if (place := _.positionOnPath(file, name)) {
            _.rings_met += 1;
            if (place < _.outermost_ring) _.outermost_ring = place;
            return false;
        }
        let is_asking_file = false;
        if (af := _.askingFile()) { is_asking_file = (af == file); }
        const is_station = !is_asking_file &&
            modules.holdsMockInVariable(file) &&
            (asked_by != .star || mayHaveName(modules, file, name));
        if (_.mode == .for_writer) {
            let told: FileId? = null;
            if (k := kept) { told = k.lookupWriter(file, name, _.sought_station); }
            const matches_sought = is_station && file == _.sought_station.file && name == _.sought_station.name;
            if (told != null || matches_sought) {
                let asked_from: FileId? = _.lastFileOnPath(modules); if (t := told) { asked_from = t; }
                _.mode = .found_writer;
                _.found_writer_way.clearRetainingCapacity();
                for (p of _.path.items) _.found_writer_way.append(p)?;
                _.steps.append(Step{
                    .station = StationStep{
                        file: _.sought_station.file,
                        name: _.sought_station.name,
                        asked_by: asked_by,
                        asked_from: asked_from,
                        behind: 0,
                        is_on_cycle: false,
                    },
                })?;
                return true;
            }
        }
        const asked_from = _.lastFileOnPath(modules);
        const is_left_out = modules.isLeftOut(ModuleRef{ .file = file });
        const req_importer: FileId? = if (asked_by == .name && is_left_out) asked_from else null;
        const request = RequestKey{ file: file, name: name, asked_by: asked_by, importer: req_importer, };
        const is_answer_reused = (asked_by == .name) || !is_station;
        if (is_answer_reused) {
            if (cached_found := _.findAnswer(request)) {
                if (is_station && !cached_found) {
                    const behind = _.steps.items.len + 1;
                    _.count_of_stations += 1;
                    _.steps.append(Step{
                        .station = StationStep{ file: file, name: name, asked_by: asked_by, asked_from: asked_from, behind: behind, is_on_cycle: false, },
                    })?;
                }
                return cached_found;
            }
        }
        const enclosing_station: usize? = if (_.stations_on_path.items.len > 0) _.stations_on_path.items[_.stations_on_path.items.len - 1] else null;
        const may_use_namespace = (asked_by == .name && !is_left_out) || (asked_by == .star && is_station);
        if (may_use_namespace) {
            if (emitted := _.findEmitted(file, name)) {
                if (emitted.has_inner_station) {
                    if (is_station) {
                        const behind = _.steps.items.len + 2;
                        _.count_of_stations += 1;
                        _.steps.append(Step{
                            .station = StationStep{ file: file, name: name, asked_by: asked_by, asked_from: asked_from, behind: behind, is_on_cycle: false, },
                        })?;
                    }
                    const ends_way = (asked_by == .name) && emitted.is_found;
                    _.steps.append(Step{
                        .file_itself = FileItselfStep{ file: file, name: name, ends_way: ends_way, },
                    })?;
                    return ends_way;
                }
            }
        }
        _.path.append(FileAtomPair{ file: file, name: name })?;
        const station_idx = _.steps.items.len;
        const saved_station_count = _.count_of_stations;
        if (is_station) {
            _.count_of_stations += 1;
            _.stations_on_path.append(station_idx)?;
            _.steps.append(Step{
                .station = StationStep{ file: file, name: name, asked_by: asked_by, asked_from: asked_from, behind: 0, is_on_cycle: false, },
            })?;
        }
        const place_on_path = _.path.items.len - 1;
        const saved_outermost_ring = _.outermost_ring;
        _.outermost_ring = std.math.maxInt(usize);
        let declared_matches = false;
        if (di := _.declaredIn()) { declared_matches = (di == file); }
        const is_named = (asked_by != .star) || (is_station && declared_matches);
        let is_found = false;
        if (asked_by == .star && _.lacksTable(modules, file, name)) {
            const ns_asked: NamespaceAsked = if (is_station) NamespaceAsked{ .behind_its_mock = undefined } else NamespaceAsked{ .as_imported = undefined };
            _.steps.append(Step{
                .module_without_table = ModuleWithoutTableStep{
                    module: ModuleRef{ .file = file },
                    name: name,
                    asked: ns_asked,
                },
            })?;
            is_found = false;
        } else { is_found = _.askExports(modules, kept, file, name, is_named)?; }
        const end_idx = _.steps.items.len;
        if (is_station) { * = _.stations_on_path.pop(); }
        const extra_station: usize = if (is_station) 1 else 0;
        const has_inner = _.count_of_stations > saved_station_count + extra_station;
        _.storeEmitted(file, name, has_inner, is_found)?;
        if (is_station) {
            switch (_.steps.items[station_idx]) {
                .station st => {
                    let updated = st;
                    updated.behind = end_idx;
                    updated.is_on_cycle = _.outermost_ring < place_on_path;
                    _.steps.items[station_idx] = Step{ .station = updated };
                },
                else => {},
            }
        }
        if (saved_outermost_ring < _.outermost_ring) { _.outermost_ring = saved_outermost_ring; }
        * = _.path.pop();
        if (is_answer_reused) { _.storeAnswer(request, is_found, enclosing_station)?; }
        return is_found && !(is_station && asked_by == .star);
    }
    fn askExports(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom, is_named: bool): bool! {
        if (ho := modules.findWhatHandsOnNames(file, name)) {
            switch (ho.module) {
                .file next => return _.ask(modules, kept, next, ho.name, .name),
                else => {},
            }
        }
        const exp_opt = _.findListed(modules, file, name);
        if (exp := exp_opt) {
            switch (exp.binding) {
                .indirect ind => {
                    if (exp.origin != .own) { return _.askStarsAsWritten(modules, kept, file, name); }
                    return switch (ind.module) { .file next => _.ask(modules, kept, next, ind.name, .name), else => false, };
                },
                .variable sym => {
                    if (sym.file != file) {
                        if (exp.origin != .own) {
                            if (found := _.askStarsThatBring(modules, kept, file, name)?) { return found; }
                        }
                        const sub_asked: AskedBy = if (exp.origin == .star) .star else .name;
                        if (decl := _.findDeclared(modules, sym, name)) { return _.ask(modules, kept, sym.file, decl.name, sub_asked); }
                        return false;
                    }
                    return _.endAtDeclaration(file, name);
                },
                .synthetic syn_id => {
                    if (exp.origin != .own) {
                        if (found := _.askStarsThatBring(modules, kept, file, name)?) { return found; }
                    }
                    const syn = modules.syntheticExport(syn_id);
                    switch (syn.module) {
                        .file next => { if (next != file) return _.ask(modules, kept, next, syn.name, .name); },
                        else => {},
                    }
                    return _.endAtDeclaration(file, name);
                },
                .namespace => return _.endAtDeclaration(file, name),
            }
        }
        if (is_named && modules.kind(file) == .commonjs) { return _.endAtDeclaration(file, name); }
        if (modules.isBroughtByStar(file, name)) { return _.askStarsAsWritten(modules, kept, file, name); }
        return _.askStars(modules, kept, file, name);
    }
    fn endAtDeclaration(*_, file: FileId, name: Atom): bool! {
        let is_of_binding = true;
        if (end := _.declaredIn()) {
            is_of_binding = false;
            for (p of _.path.items) {
                if (p.file == end) {
                    is_of_binding = true;
                    break;
                }
            }
        }
        if (is_of_binding) {
            _.steps.append(Step{ .declaration = undefined })?;
        } else {
            _.steps.append(Step{ .other_declaration = OtherDeclarationStep{ file: file, name: name } })?;
        }
        return true;
    }
    fn askStarsThatBring(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom): bool?! {
        if (k := kept) {
            const idx = k.ensureStarsThatBring(modules, file)?;
            if (k.stars_that_bring.items[idx].has_dynamic_star) {
                const res = _.askStarsAsWritten(modules, kept, file, name)?;
                return res;
            }
            let places = k.stars_that_bring.items[idx].places.of(_.allocator, modules, name)?;
            defer places.deinit();
            const rings_before = _.rings_met;
            const named = modules.filesNamedByStars(file);
            let is_found = false;
            for (p of places.items) {
                if (_.ask(modules, kept, named[p], name, .star)?) {
                    is_found = true;
                    break;
                }
            }
            if (is_found || rings_before != _.rings_met) return is_found;
            return null;
        }
        for (req of modules.requests(file)) {
            if (req.isDynamicStarExport()) {
                const res = _.askStarsAsWritten(modules, kept, file, name)?;
                return res;
            }
        }
        const rings_before = _.rings_met;
        let is_found = false;
        for (next of modules.filesNamedByStars(file)) {
            if (_.ask(modules, kept, next, name, .star)?) {
                is_found = true;
                break;
            }
        }
        if (is_found || rings_before != _.rings_met) return is_found;
        return null;
    }
    fn askStars(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom): bool! {
        return _.askStarsFiltered(modules, kept, file, name, true);
    }
    fn askStarsAsWritten(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom): bool! {
        return _.askStarsFiltered(modules, kept, file, name, false);
    }
    fn askStarsFiltered(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, file: FileId, name: Atom, dynamic_only: bool): bool! {
        if (name == KNOWN_DEFAULT_ATOM) return false;
        let holder: FileId = file;
        if (lf := _.lastFileOnPath(modules)) {
            holder = lf;
        } else if (af := _.askingFile()) { holder = af; }
        if (k := kept) {
            let stars = k.findStarsAsWritten(_.allocator, modules, file, name)?;
            defer stars.deinit();
            for (req of stars.items) {
                const ok = if (dynamic_only) req.isDynamicStarExport() else req.isStarExport();
                if (ok) { if (_.askStar(modules, kept, req.target, name, holder)?) return true; }
            }
            return false;
        }
        for (req of modules.requests(file)) {
            const ok = if (dynamic_only) req.isDynamicStarExport() else req.isStarExport();
            if (ok) { if (_.askStar(modules, kept, req.target, name, holder)?) return true; }
        }
        return false;
    }
    fn askStar(*_, modules: ModuleGraph, kept: (*KeptBetweenWays)?, target: ModuleRef, name: Atom, holder: FileId): bool! {
        return switch (target) {
            .file f => _.ask(modules, kept, f, name, .star),
            else => {
                if (!modules.hasExportTable(target)) {
                    _.steps.append(Step{
                        .module_without_table = ModuleWithoutTableStep{
                            module: target,
                            name: name,
                            asked: NamespaceAsked{ .through_star_of = holder },
                        },
                    })?;
                }
                return false;
            },
        };
    }
}

pub fn findWayToDeclaration(
    allocator: std.mem.Allocator,
    modules: ModuleGraph,
    kept: (*KeptBetweenWays)?,
    asking_file: FileId?,
    asked: FileAtomPair,
): std.array_list.Managed(Step)! { return findWayToDeclarationIn(allocator, modules, kept, asking_file, asked, null, false); }
fn findWayToDeclarationIn(
    allocator: std.mem.Allocator,
    modules: ModuleGraph,
    kept: (*KeptBetweenWays)?,
    asking_file: FileId?,
    asked: FileAtomPair,
    declared_in: FileId?,
    leads_to_mocked_built_in: bool,
): std.array_list.Managed(Step)! {
    if (!modules.reachesMock(asked.file) && !leads_to_mocked_built_in) { return std.array_list.Managed(Step).init(allocator); }
    let way = WayToDeclaration.initForDeclaration(allocator, asking_file, declared_in);
    defer way.~init();
    * = way.ask(modules, kept, asked.file, asked.name, .statement)?;
    let out = std.array_list.Managed(Step).init(allocator);
    errdefer out.deinit();
    for (st of way.steps.items) out.append(st)?;
    return out;
}

pub fn findFileThatAsksMock(
    allocator: std.mem.Allocator,
    modules: ModuleGraph,
    kept: *KeptBetweenWays,
    holder: FileId,
    export_item: ModuleExport,
): FileId?! {
    let declared = FileAtomPair{ file: 0, name: 0 };
    switch (export_item.binding) {
        .variable sym => {
            const found = kept.findDeclared(modules, sym, export_item.name) ?? return null;
            declared = FileAtomPair{ file: sym.file, name: found.name };
        },
        .synthetic syn_id => {
            const syn = modules.syntheticExport(syn_id);
            switch (syn.module) {
                .file f => {
                    declared = FileAtomPair{ file: f, name: syn.name };
                },
                else => return null,
            }
        },
        .namespace => return null,
        .indirect => return null,
    }
    if (!modules.reachesMock(holder) || !modules.holdsMockInVariable(declared.file)) { return null; }
    let way = WayToDeclaration.initForWriter(allocator, declared);
    defer way.~init();
    * = way.ask(modules, kept, holder, export_item.name, .statement)?;
    let writer: FileId? = null;
    for (st of way.steps.items) {
        switch (st) {
            .station s => {
                if (s.file == declared.file && s.name == declared.name) {
                    writer = s.asked_from;
                    break;
                }
            },
            else => {},
        }
    }
    if (w := writer) {
        if (way.rings_met == 0 && way.mode == .found_writer) {
            let count: usize = way.found_writer_way.items.len;
            let idx: usize = way.found_writer_way.items.len;
            while (idx > 0) {
                idx -= 1;
                if (way.found_writer_way.items[idx].file == w) {
                    count = idx + 1;
                    break;
                }
            }
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const pair = way.found_writer_way.items[i];
                if (modules.kind(pair.file) != .commonjs && !modules.holdsMockInVariable(pair.file)) {
                    kept.recordWriter(pair, declared, w)?;
                }
            }
        }
    }
    return writer;
}

pub fn hasStation(steps: []const Step): bool {
    for (st of steps) {
        switch (st) {
            .station => return true,
            else => {},
        }
    }
    return false;
}
/// Whether the import is bound to what the steps lead to.
pub fn endsAtBinding(steps: []const Step): bool {
    if (hasStation(steps)) return false;
    for (st of steps) {
        switch (st) {
            .other_declaration => return false,
            else => {},
        }
    }
    return true;
}

pub fn hasDeclaration(steps: []const Step): bool {
    for (st of steps) {
        switch (st) {
            .declaration => return true,
            .module_without_table m => { if (m.asked.isBehindItsMock()) return true; },
            else => {},
        }
    }
    return false;
}

pub fn findWhatBindingLeadsTo(modules: ModuleGraph, binding: ImportBinding): FileAtomPair? {
    return switch (binding) {
        .variable sym => {
            if (!modules.reachesMock(sym.file)) return null;
            for (exp of modules.exports(sym.file)) {
                switch (exp.binding) {
                    .variable d => {
                        if (d.eql(sym)) return FileAtomPair{ file: sym.file, name: exp.name };
                    },
                    else => {},
                }
            }
            return null;
        },
        .synthetic syn_id => {
            const syn = modules.syntheticExport(syn_id);
            return switch (syn.module) {
                .file f => FileAtomPair{ file: f, name: syn.name },
                else => null,
            };
        },
        .exports_obj m => switch (m) {
            .file f => FileAtomPair{ file: f, name: KNOWN_DEFAULT_ATOM },
            else => null,
        },
        .namespace_read ind => switch (ind.module) {
            .file f => FileAtomPair{ file: f, name: ind.name },
            else => null,
        },
        .other => null,
    };
}

pub fn findMockedBuiltInBehind(modules: ModuleGraph, reader: FileId, binding: ImportBinding): (struct { module: RuntimeModule, name: Atom })? {
    const syn_id = switch (binding) { .synthetic id => id, else => return null, };
    const syn = modules.syntheticExport(syn_id);
    const rm = switch (syn.module) { .runtime r => r, else => return null, };
    const is_code_of_bun = modules.kind(reader) == .runtime_source || modules.isLibrary(reader);
    if (!is_code_of_bun && modules.isNamedByMock(ModuleRef{ .runtime = rm })) {
        return .{ module: rm, name: syn.name };
    }
    return null;
}

pub fn findFileThatNamesBuiltIn(
    allocator: std.mem.Allocator,
    modules: ModuleGraph,
    reader: FileId,
    asked: FileAtomPair?,
): FileId! {
    let cur = asked ?? return reader;
    let seen = std.array_list.Managed(FileAtomPair).init(allocator);
    defer seen.deinit();
    let holder: FileId = reader;
    while (true) {
        let already = false;
        for (s of seen.items) {
            if (s.eql(cur)) {
                already = true;
                break;
            }
        }
        if (already) break;
        seen.append(cur)?;
        if (!modules.isLeftOut(ModuleRef{ .file = cur.file })) { holder = cur.file; }
        if (ho := modules.findWhatHandsOnNames(cur.file, cur.name)) {
            switch (ho.module) {
                .file next => {
                    cur = FileAtomPair{ file: next, name: ho.name };
                    continue;
                },
                else => {},
            }
        }
        let next_found = false;
        for (exp of modules.exports(cur.file)) {
            if (exp.name == cur.name) {
                switch (exp.binding) {
                    .indirect ind => {
                        switch (ind.module) {
                            .file next => {
                                cur = FileAtomPair{ file: next, name: ind.name };
                                next_found = true;
                            },
                            else => {},
                        }
                    },
                    .synthetic syn_id => {
                        const syn = modules.syntheticExport(syn_id);
                        switch (syn.module) {
                            .file next => {
                                if (next != cur.file) {
                                    cur = FileAtomPair{ file: next, name: syn.name };
                                    next_found = true;
                                }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
                break;
            }
        }
        if (!next_found) break;
    }
    return holder;
}

pub fn findWayOfRead(
    allocator: std.mem.Allocator,
    modules: ModuleGraph,
    kept: (*KeptBetweenWays)?,
    reader: FileId,
    binding: ImportBinding,
    asked: FileAtomPair?,
): std.array_list.Managed(Step)! {
    const end_opt = findWhatBindingLeadsTo(modules, binding);
    const declared_in: FileId? = if (e := end_opt) e.file else null;
    const leads_to_mocked_built_in = findMockedBuiltInBehind(modules, reader, binding) != null;
    let steps = if (a := asked)
        findWayToDeclarationIn(allocator, modules, kept, reader, a, declared_in, leads_to_mocked_built_in)?
    else
        std.array_list.Managed(Step).init(allocator);
    errdefer steps.deinit();
    if (end := end_opt) {
        let is_station_of_end = false;
        for (st of steps.items) {
            switch (st) {
                .station s => {
                    if (s.file == end.file) {
                        is_station_of_end = true;
                        break;
                    }
                },
                else => {},
            }
        }
        if (!is_station_of_end && !hasDeclaration(steps.items)) {
            const first = steps.items.len;
            let more = findWayToDeclaration(allocator, modules, kept, reader, end)?;
            defer more.deinit();
            for (st of more.items) {
                switch (st) {
                    .station s => {
                        let adjusted = s;
                        if (adjusted.asked_by == .statement) {
                            if (a := asked) { if (a.file != adjusted.file) adjusted.asked_by = .name; }
                        }
                        adjusted.behind = adjusted.behind + first;
                        steps.append(Step{ .station = adjusted })?;
                    },
                    else => steps.append(st)?,
                }
            }
        }
    }
    return steps;
}

// ============================================================================
// IR Emission Plan for `emit_behind_stations`
// ============================================================================
pub const IrOpKind = enum(u8) {
    create_var = 0,
    write_var = 1,
    read_var = 2,
    create_block = 3,
    jump = 4,
    branch = 5,
    split_type = 6,
    split_truthy = 7,
    module_namespace = 8,
    namespace_seen_by = 9,
    sees_mock_of = 10,
    mock_seen_by = 11,
    emit_has = 12,
    read_off = 13,
    read_without_mock = 14,
    undef_val = 15,
};
pub struct StationEmitter {
    allocator: std.mem.Allocator,
    next_block: BlockId = 0,
    next_var: VariableId = 0,
    next_val: ValueId = 1,
    ops: std.array_list.Managed(IrOpKind),
    static fn init(allocator: std.mem.Allocator): StationEmitter {
        return StationEmitter{ allocator: allocator, ops: std.array_list.Managed(IrOpKind).init(allocator), };
    }
    ~init() { _.ops.deinit(); }
    fn createBlock(*_): BlockId! {
        const id = _.next_block;
        _.next_block += 1;
        _.ops.append(.create_block)?;
        return id;
    }
    fn createVariable(*_): VariableId! {
        const id = _.next_var;
        _.next_var += 1;
        _.ops.append(.create_var)?;
        return id;
    }
    fn emitOp(*_, op: IrOpKind): ValueId! {
        _.ops.append(op)?;
        const v = _.next_val;
        _.next_val += 1;
        return v;
    }
}
pub struct RequestedImport { request: FileAtomPair?, passed_by: FileId?, holders: []const FileId, }

pub fn emitBehindStations(
    allocator: std.mem.Allocator,
    emitter: *StationEmitter,
    modules: ModuleGraph,
    kept: *KeptBetweenWays,
    own_file: FileId,
    binding: ImportBinding,
    requested_import: RequestedImport,
    bound_by: BoundBy,
): ValueId! {
    const asked = requested_import.request;
    const belongs_to_other_importer = (requested_import.passed_by != null) && (requested_import.holders.len == 0);
    const reads_links = (bound_by == .statement) && !belongs_to_other_importer && modules.hasInstances(own_file);
    let steps = findWayOfRead(allocator, modules, kept, own_file, binding, asked)?;
    defer steps.deinit();
    const runtime_station = findMockedBuiltInBehind(modules, own_file, binding);
    if (endsAtBinding(steps.items) && runtime_station == null) { return emitter.emitOp(.read_without_mock); }
    let is_brought_by_star = false;
    if (rs := runtime_station) {
        for (st of steps.items) {
            switch (st) {
                .module_without_table m => {
                    switch (m.module) {
                        .runtime r => {
                            switch (m.asked) {
                                .through_star_of => { if (r == rs.module && m.name == rs.name) is_brought_by_star = true; },
                                else => {},
                            }
                        },
                        else => {},
                    }
                },
                else => {},
            }
        }
    }
    const is_asked_only_of_built_in = !hasStation(steps.items);
    const place_without_declaration: usize? = if (!hasDeclaration(steps.items)) steps.items.len else null;
    if (place_without_declaration != null) {
        steps.append(Step{ .declaration = undefined })?;
    }
    * = emitter.createVariable()?;
    * = emitter.createBlock()?; // join
    const nothing_idx = steps.items.len;
    const decl_idx = steps.items.len + 1;
    let blocks = std.array_list.Managed(BlockId?).init(allocator);
    defer blocks.deinit();
    let ends_question = std.array_list.Managed(bool).init(allocator);
    defer ends_question.deinit();
    let is_inside_question = std.array_list.Managed(bool).init(allocator);
    defer is_inside_question.deinit();
    let init_i: usize = 0;
    while (init_i < steps.items.len + 2) : (init_i += 1) {
        blocks.append(null)?;
        ends_question.append(false)?;
        is_inside_question.append(false)?;
    }
    blocks.items[0] = emitter.createBlock()?;
    let end_of_widest: usize = 0;
    let st_i: usize = 0;
    while (st_i < steps.items.len) : (st_i += 1) {
        is_inside_question.items[st_i] = st_i < end_of_widest;
        switch (steps.items[st_i]) {
            .station s => {
                if (s.asked_by == .star && s.behind > st_i + 1) {
                    ends_question.items[s.behind] = true;
                    if (s.behind > end_of_widest) end_of_widest = s.behind;
                }
            },
            else => {},
        }
    }
    let end_of_question: VariableId? = null;
    if (end_of_widest > 0) {
        end_of_question = emitter.createVariable()?;
        * = emitter.emitOp(.write_var)?;
    }
    if (runtime_station != null && is_asked_only_of_built_in && !reads_links) {
        * = emitter.emitOp(.split_type)?;
        if (blocks.items[decl_idx] == null) blocks.items[decl_idx] = emitter.createBlock()?;
        * = emitter.emitOp(.jump)?;
        * = emitter.emitOp(.jump)?;
    } else { * = emitter.emitOp(.jump)?; }
    let index: usize = 0;
    while (index < steps.items.len) : (index += 1) {
        if (blocks.items[index] == null) continue;
        if (end_of_question != null && ends_question.items[index]) {
            * = emitter.emitOp(.read_var)?;
            * = emitter.emitOp(.split_truthy)?;
            * = emitter.createBlock()?;
            * = emitter.emitOp(.write_var)?;
            * = emitter.emitOp(.jump)?;
            * = emitter.emitOp(.jump)?;
        }
        const has_question = (end_of_question != null) && is_inside_question.items[index];
        let is_way_left = false;
        let rem: usize = index + 1;
        while (rem < steps.items.len) : (rem += 1) {
            switch (steps.items[rem]) {
                .declaration => {},
                else => {
                    is_way_left = true;
                    break;
                },
            }
        }
        switch (steps.items[index]) {
            .module_without_table m => {
                if (is_way_left || !m.asked.isBehindItsMock()) {
                    switch (m.asked) {
                        .through_star_of => { * = emitter.emitOp(.namespace_seen_by)?; },
                        else => { * = emitter.emitOp(.module_namespace)?; },
                    }
                    * = emitter.emitOp(.emit_has)?;
                    * = emitter.emitOp(.split_truthy)?;
                    if (blocks.items[index + 1] == null) blocks.items[index + 1] = emitter.createBlock()?;
                    * = emitter.emitOp(.jump)?;
                    if (has_question) {
                        * = emitter.emitOp(.read_var)?;
                        * = emitter.emitOp(.split_truthy)?;
                        if (blocks.items[nothing_idx] == null) blocks.items[nothing_idx] = emitter.createBlock()?;
                        * = emitter.emitOp(.jump)?;
                    }
                    * = emitter.emitOp(.read_off)?;
                    * = emitter.emitOp(.write_var)?;
                    * = emitter.emitOp(.jump)?;
                } else {
                    if (has_question) {
                        * = emitter.emitOp(.read_var)?;
                        * = emitter.emitOp(.split_truthy)?;
                        * = emitter.emitOp(.module_namespace)?;
                        * = emitter.emitOp(.emit_has)?;
                        * = emitter.emitOp(.split_truthy)?;
                        if (blocks.items[index + 1] == null) blocks.items[index + 1] = emitter.createBlock()?;
                        * = emitter.emitOp(.jump)?;
                        if (blocks.items[nothing_idx] == null) blocks.items[nothing_idx] = emitter.createBlock()?;
                        * = emitter.emitOp(.jump)?;
                    }
                    if (blocks.items[decl_idx] == null) blocks.items[decl_idx] = emitter.createBlock()?;
                    * = emitter.emitOp(.jump)?;
                }
            },
            .file_itself fi => {
                * = emitter.emitOp(.module_namespace)?;
                * = emitter.emitOp(.emit_has)?;
                * = emitter.emitOp(.split_truthy)?;
                const lacking_idx = if (fi.ends_way) nothing_idx else index + 1;
                if (blocks.items[lacking_idx] == null) blocks.items[lacking_idx] = emitter.createBlock()?;
                * = emitter.emitOp(.jump)?;
                if (has_question) {
                    * = emitter.emitOp(.read_var)?;
                    * = emitter.emitOp(.split_truthy)?;
                    if (blocks.items[nothing_idx] == null) blocks.items[nothing_idx] = emitter.createBlock()?;
                    * = emitter.emitOp(.jump)?;
                }
                * = emitter.emitOp(.read_off)?;
                * = emitter.emitOp(.write_var)?;
                * = emitter.emitOp(.jump)?;
            },
            .other_declaration => {
                * = emitter.emitOp(.module_namespace)?;
                * = emitter.emitOp(.emit_has)?;
                * = emitter.emitOp(.split_truthy)?;
                if (blocks.items[index + 1] == null) blocks.items[index + 1] = emitter.createBlock()?;
                * = emitter.emitOp(.jump)?;
                * = emitter.emitOp(.read_off)?;
                * = emitter.emitOp(.write_var)?;
                * = emitter.emitOp(.jump)?;
            },
            .declaration => {
                if (has_question) {
                    * = emitter.emitOp(.read_var)?;
                    * = emitter.emitOp(.split_truthy)?;
                    if (blocks.items[nothing_idx] == null) blocks.items[nothing_idx] = emitter.createBlock()?;
                    * = emitter.emitOp(.jump)?;
                }
                if (blocks.items[decl_idx] == null) blocks.items[decl_idx] = emitter.createBlock()?;
                * = emitter.emitOp(.jump)?;
            },
            .station s => {
                * = emitter.emitOp(.split_type)?;
                if (blocks.items[index + 1] == null) blocks.items[index + 1] = emitter.createBlock()?;
                * = emitter.emitOp(.jump)?;
                * = emitter.emitOp(.sees_mock_of)?;
                * = emitter.createBlock()?;
                * = emitter.emitOp(.branch)?;
                * = emitter.emitOp(.mock_seen_by)?;
                if (s.asked_by != .statement) {
                    * = emitter.emitOp(.emit_has)?;
                    * = emitter.emitOp(.split_truthy)?;
                    let lacking_idx: usize = nothing_idx;
                    if (s.asked_by == .star) {
                        if (pwd := place_without_declaration) {
                            lacking_idx = if (s.behind == pwd) nothing_idx else s.behind;
                        } else { lacking_idx = s.behind; }
                    }
                    if (blocks.items[lacking_idx] == null) blocks.items[lacking_idx] = emitter.createBlock()?;
                    const has_own_steps = (s.asked_by == .star) && (s.behind > index + 1);
                    if (end_of_question != null && has_own_steps) {
                        * = emitter.emitOp(.sees_mock_of)?;
                        * = emitter.createBlock()?;
                        * = emitter.emitOp(.branch)?;
                        * = emitter.emitOp(.read_var)?;
                        * = emitter.emitOp(.split_truthy)?;
                        * = emitter.emitOp(.jump)?;
                        * = emitter.emitOp(.write_var)?;
                        * = emitter.emitOp(.jump)?;
                    } else { * = emitter.emitOp(.jump)?; }
                }
                * = emitter.emitOp(.read_off)?;
                * = emitter.emitOp(.write_var)?;
                * = emitter.emitOp(.jump)?;
            },
        }
    }
    if (blocks.items[nothing_idx] != null) {
        * = emitter.emitOp(.undef_val)?;
        * = emitter.emitOp(.write_var)?;
        * = emitter.emitOp(.jump)?;
    }
    if (blocks.items[decl_idx] != null) {
        if (runtime_station != null) {
            * = emitter.emitOp(.split_type)?;
            * = emitter.createBlock()?;
            if (is_brought_by_star) {
                * = emitter.emitOp(.undef_val)?;
                * = emitter.emitOp(.write_var)?;
                * = emitter.emitOp(.jump)?;
            } else {
                const holder = findFileThatNamesBuiltIn(allocator, modules, own_file, asked)?;
                const is_handed_on = holder != own_file;
                * = emitter.emitOp(.sees_mock_of)?;
                * = emitter.createBlock()?;
                * = emitter.emitOp(.branch)?;
                * = emitter.emitOp(.mock_seen_by)?;
                if (is_handed_on) {
                    * = emitter.emitOp(.emit_has)?;
                    * = emitter.emitOp(.split_truthy)?;
                    * = emitter.emitOp(.undef_val)?;
                    * = emitter.emitOp(.write_var)?;
                    * = emitter.emitOp(.jump)?;
                }
                * = emitter.emitOp(.read_off)?;
                * = emitter.emitOp(.write_var)?;
                * = emitter.emitOp(.jump)?;
            }
            * = emitter.emitOp(.jump)?;
        }
        * = emitter.emitOp(.read_without_mock)?;
        * = emitter.emitOp(.write_var)?;
        * = emitter.emitOp(.jump)?;
    }
    if (end_of_question != null) {
        * = emitter.emitOp(.read_var)?;
        * = emitter.emitOp(.split_truthy)?;
        * = emitter.createBlock()?;
        * = emitter.emitOp(.undef_val)?;
        * = emitter.emitOp(.write_var)?;
        * = emitter.emitOp(.jump)?;
        * = emitter.emitOp(.jump)?;
    }
    return emitter.emitOp(.read_var);
}

// ============================================================================
// Verification tests for test_run_ways
// ============================================================================

pub fn testMayHaveNameAndPlacesOfStars(allocator: std.mem.Allocator)! {
    let graph = ModuleGraph.init(allocator);
    defer graph.~init();
    const f0 = graph.addFile()?;
    const f1 = graph.addFile()?;
    graph.files.items[f1].holds_mock_in_variable = true;
    graph.files.items[f1].has_mock_names_list = true;
    graph.files.items[f1].mock_names.append(42)?;
    std.testing.expect(mayHaveName(graph, f1, 42))?;
    std.testing.expect(!mayHaveName(graph, f1, 99))?;
    let places = PlacesOfStars.init(allocator);
    defer places.~init();
    places.add(graph, 0, ModuleRef{ .file = f1 })?;
    let p42 = places.of(allocator, graph, 42)?;
    defer p42.deinit();
    std.testing.expectEqual(@as(usize, 1), p42.items.len)?;
    std.testing.expectEqual(@as(u32, 0), p42.items[0])?;
    let p99 = places.of(allocator, graph, 99)?;
    defer p99.deinit();
    std.testing.expectEqual(@as(usize, 0), p99.items.len)?;
    * = f0;
}

pub fn testFindWayToDeclarationAndEmitBehindStations(allocator: std.mem.Allocator)! {
    let graph = ModuleGraph.init(allocator);
    defer graph.~init();
    const reader = graph.addFile()?;
    const mid = graph.addFile()?;
    const leaf = graph.addFile()?;
    graph.files.items[mid].reaches_mock = true;
    graph.files.items[mid].holds_mock_in_variable = true;
    graph.files.items[mid].exports.append(ModuleExport{
        name: 10,
        binding: ExportBinding{ .indirect = IndirectBinding{ module: ModuleRef{ .file = leaf }, name: 10 } },
        origin: .own,
    })?;
    graph.files.items[leaf].reaches_mock = true;
    graph.files.items[leaf].exports.append(ModuleExport{
        name: 10,
        binding: ExportBinding{ .variable = Sym{ file: leaf, index: 0 } },
        origin: .own,
    })?;
    let kept = KeptBetweenWays.init(allocator);
    defer kept.~init();
    let steps = findWayToDeclaration(allocator, graph, *kept, reader, FileAtomPair{ file: mid, name: 10 })?;
    defer steps.deinit();
    std.testing.expect(hasStation(steps.items))?;
    std.testing.expect(hasDeclaration(steps.items))?;
    std.testing.expect(!endsAtBinding(steps.items))?;
    let emitter = StationEmitter.init(allocator);
    defer emitter.~init();
    const val = emitBehindStations(
        allocator,
        *emitter,
        graph,
        *kept,
        reader,
        ImportBinding{ .variable = Sym{ file: leaf, index: 0 } },
        RequestedImport{
            request: FileAtomPair{ file: mid, name: 10 },
            passed_by: null,
            holders: [],
        },
        .statement,
    )?;
    std.testing.expect(val > 0)?;
    std.testing.expect(emitter.ops.items.len > 4)?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testMayHaveNameAndPlacesOfStars(allocator)?;
    testFindWayToDeclarationAndEmitBehindStations(allocator)?;
}
