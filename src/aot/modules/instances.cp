// Source: bun-v1.5.0 src/aot/modules/instances.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import reexport_mod from "./reexport_paths.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const Atom = bindings_mod.Atom;
pub const SymbolId = bindings_mod.SymbolId;
pub const ExportBinding = bindings_mod.ExportBinding;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ModuleExport = bindings_mod.ModuleExport;
pub const ModuleRequest = bindings_mod.ModuleRequest;
pub const RequestForm = bindings_mod.RequestForm;
pub const SyntheticExport = bindings_mod.SyntheticExport;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ImportPhase = interop_mod.ImportPhase;
pub const ModuleKind = interop_mod.ModuleKind;
pub const PathStep = reexport_mod.PathStep;
pub const ReexportPath = reexport_mod.ReexportPath;
pub const Request = reexport_mod.Request;
pub const ReexportPaths = reexport_mod.ReexportPaths;
pub const ReexportGraphView = reexport_mod.ReexportGraphView;
pub const RequestPredicate = reexport_mod.RequestPredicate;

pub struct LoaderFieldEntry { field: u32, module: ModuleRef }
pub struct SplitPathResult { files: std.array_list.Managed(FileId), field: u32?, ~init() { _.files.deinit(); } }
pub struct NameStarEntry { name: Atom, file: FileId }
pub struct HandedOnTarget { module: ModuleRef, listed: Atom }
pub struct SiteRuntimeEntry { kind: ImportSiteKind, runtime: RuntimeModule? }

pub struct InstanceLayout {
    exports: std.array_list.Managed(SymbolId),
    links: std.array_list.Managed(FileId),
    mocks: std.array_list.Managed(ModuleRef),
    reexports: std.array_list.Managed(ReexportPath),
    found_by_loader: std.array_list.Managed(ModuleRef),
    places_of_reexports: std.AutoHashMap(u32, u32),

    ~init() {
        _.exports.deinit();
        _.links.deinit();
        _.mocks.deinit();
        _.reexports.deinit();
        _.found_by_loader.deinit();
        _.places_of_reexports.deinit();
    }

    fn exportsSlice(): []const SymbolId { return _.exports.items; }
    fn linksSlice(): []const FileId { return _.links.items; }
    fn mocksSlice(): []const ModuleRef { return _.mocks.items; }
    fn reexportsSlice(): []const ReexportPath { return _.reexports.items; }

    fn fieldOfExport(symbol: SymbolId): u32? {
        let lo: usize = 0;
        let hi: usize = _.exports.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.exports.items[mid] == symbol) return u32(mid);
            if (_.exports.items[mid] < symbol) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn fieldOfLink(target: FileId): u32? {
        let lo: usize = 0;
        let hi: usize = _.links.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.links.items[mid].raw == target.raw) return u32(_.exports.items.len + mid);
            if (_.links.items[mid].raw < target.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn fieldOfMock(target: ModuleRef): u32? {
        let i: usize = 0;
        while (i < _.mocks.items.len) : (i += 1) {
            if (_.mocks.items[i].eql(target)) return u32(_.exports.items.len + _.links.items.len + i);
        }
        return null;
    }

    fn holdsMockOf(file: FileId): bool { return _.fieldOfMock(ModuleRef{ File: file }) != null; }
    fn fieldOfNamespace(phase: ImportPhase): u32 {
        const first = u32(_.exports.items.len + _.links.items.len + _.mocks.items.len);
        return switch (phase) { .Evaluation => first, .Defer => first + 1 };
    }
    fn firstFieldFoundByLoader(): u32 { return _.fieldOfNamespace(.Defer) + 1; }
    fn fieldOfScope(): u32 { return _.firstFieldFoundByLoader() + u32(_.found_by_loader.items.len); }
    fn fieldOfReexport(path: ReexportPath): u32? {
        const place = _.places_of_reexports.get(path.raw) ?? return null;
        return _.fieldOfScope() + 1 + place;
    }

    fn fieldsFoundByLoader(allocator: std.mem.Allocator): (std.array_list.Managed(LoaderFieldEntry))! {
        let out = std.array_list.Managed(LoaderFieldEntry).init(allocator);
        errdefer out.deinit();
        const base = _.firstFieldFoundByLoader();
        let i: usize = 0;
        while (i < _.found_by_loader.items.len) : (i += 1) {
            out.append(LoaderFieldEntry{ field: base + u32(i), module: _.found_by_loader.items[i] })?;
        }
        return move out;
    }
}



pub struct InstanceGraphView {
    ctx: *!?,
    reexport_paths: *ReexportPaths,
    is_reloadable_fn: *const fn (*!?, FileId): bool,
    kind_fn: *const fn (*!?, FileId): ModuleKind,
    is_code_of_program_fn: *const fn (*!?, ModuleRef): bool,
    is_left_out_fn: *const fn (*!?, ModuleRef): bool,
    exports_fn: *const fn (*!?, FileId): []const ModuleExport,
    import_binding_fn: *const fn (*!?, FileId, SymbolId): ImportBinding,
    requests_of_fn: *const fn (*!?, ModuleRef): []const ModuleRequest,
    is_found_by_loader_for_test_fn: *const fn (*!?, ModuleRef, FileId): bool,
    holds_mock_in_var_fn: *const fn (*!?, FileId): bool,
    is_named_by_mock_fn: *const fn (*!?, ModuleRef): bool,
    is_absent_module_fn: *const fn (*!?, ModuleRef): bool,
    is_library_fn: *const fn (*!?, FileId): bool,
    site_runtimes_fn: *const fn (*!?, FileId): []const SiteRuntimeEntry,
    handed_on_fn: *const fn (*!?, FileId, Atom): HandedOnTarget?,
    name_stars_fn: *const fn (*!?, FileId): []const NameStarEntry,
    synthetic_export_fn: *const fn (*!?, SyntheticExportId): SyntheticExport,
    cached_layout_fn: *const fn (*!?, FileId): (*const InstanceLayout)?,

    fn hasInstances(file: FileId): bool {
        const mref = ModuleRef{ File: file };
        return _.is_reloadable_fn(_.ctx, file)
            && _.kind_fn(_.ctx, file) == .SourceText
            && _.is_code_of_program_fn(_.ctx, mref)
            && !_.is_left_out_fn(_.ctx, mref);
    }

    fn reexportsOfName(allocator: std.mem.Allocator, file: FileId, name: Atom): (std.array_list.Managed(Request))! {
        let out = std.array_list.Managed(Request).init(allocator);
        errdefer out.deinit();
        if (handed := _.handed_on_fn(_.ctx, file, name)) {
            switch (handed.module) { .File next => out.append(Request{ file: next, name: handed.listed })?, else => {} }
        } else {
            const stars = _.name_stars_fn(_.ctx, file);
            let lo: usize = 0;
            let hi: usize = stars.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (stars[mid].name < name) lo = mid + 1 else hi = mid;
            }
            let idx = lo;
            while (idx < stars.len && stars[idx].name == name) : (idx += 1) {
                out.append(Request{ file: stars[idx].file, name: name })?;
            }
        }
        return move out;
    }

    fn asReexportGraphView(): ReexportGraphView {
        return ReexportGraphView{
            ctx: unsafe { @constCast(_) as *!? },
            reexports_of_name_fn: graphReexportsCallback,
            has_instances_fn: graphHasInstancesCallback,
        };
    }

    fn computeInstanceLayout(allocator: std.mem.Allocator, file: FileId): InstanceLayout! {
        let exports = std.array_list.Managed(SymbolId).init(allocator);
        errdefer exports.deinit();
        for (exp of _.exports_fn(_.ctx, file)) {
            switch (exp.binding) {
                .Variable v => {
                    const is_local = switch (_.import_binding_fn(_.ctx, file, v.id)) { .Local => true, else => false };
                    if (v.file.raw == file.raw && is_local) exports.append(v.id)?;
                },
                else => {},
            }
        }
        sortAndDedupU32(&exports);

        let found_by_loader = std.array_list.Managed(ModuleRef).init(allocator);
        errdefer found_by_loader.deinit();
        let targets = std.array_list.Managed(FileId).init(allocator);
        errdefer targets.deinit();
        const requests = _.requests_of_fn(_.ctx, ModuleRef{ File: file });
        for (req of requests) {
            const is_non_hoisted_import = switch (req.form) { .Import h => !h, .Require => false };
            if (!is_non_hoisted_import) continue;
            switch (req.target) {
                .File t => targets.append(t)?,
                .Facade t => targets.append(t)?,
                else => {
                    if (_.is_found_by_loader_for_test_fn(_.ctx, req.target, file) && !containsModuleRef(found_by_loader.items, req.target)) {
                        found_by_loader.append(req.target)?;
                    }
                },
            }
        }
        sortAndDedupFileId(&targets);

        let mocks = std.array_list.Managed(ModuleRef).init(allocator);
        errdefer mocks.deinit();
        for (t of targets.items) {
            if (t.raw != file.raw && _.holds_mock_in_var_fn(_.ctx, t)) {
                mocks.append(ModuleRef{ File: t })?;
            }
        }
        if (!_.is_library_fn(_.ctx, file)) {
            for (sr of _.site_runtimes_fn(_.ctx, file)) {
                const is_stmt = switch (sr.kind) { .Import, .ExportFrom, .ExportStar => true, else => false };
                if (!is_stmt) continue;
                if (rt := sr.runtime) {
                    const mref = ModuleRef{ Runtime: rt };
                    if (_.is_named_by_mock_fn(_.ctx, mref) && !containsModuleRef(mocks.items, mref)) {
                        mocks.append(mref)?;
                    }
                }
            }
        }
        for (req of requests) {
            if (_.is_absent_module_fn(_.ctx, req.target) && !containsModuleRef(mocks.items, req.target)) {
                mocks.append(req.target)?;
            }
        }
        let w: usize = 0;
        for (t of targets.items) {
            if (_.hasInstances(t)) { targets.items[w] = t; w += 1; }
        }
        targets.items.len = w;

        let reexports = std.array_list.Managed(ReexportPath).init(allocator);
        errdefer reexports.deinit();
        let places = std.AutoHashMap(u32, u32).init(allocator);
        errdefer places.deinit();
        for (exp of _.exports_fn(_.ctx, file)) {
            if (!exp.is_read_from_object) continue;
            const path = _.findReexportPath(file, exp.name, exp.binding)? ?? continue;
            const st = _.reexport_paths.step(path);
            const is_direct = st.rest == null && binarySearchFileId(targets.items, st.file);
            if (!is_direct) {
                const gop = places.getOrPut(path.raw)?;
                if (!gop.found_existing) {
                    gop.value_ptr.* = u32(reexports.items.len);
                    reexports.append(path)?;
                }
            }
        }
        return InstanceLayout{
            exports: move exports,
            links: move targets,
            mocks: move mocks,
            reexports: move reexports,
            found_by_loader: move found_by_loader,
            places_of_reexports: move places,
        };
    }

    fn fieldOfPath(holder: FileId, path: ReexportPath): u32? {
        const fields = _.cached_layout_fn(_.ctx, holder) ?? return null;
        const st = _.reexport_paths.step(path);
        if (st.rest == null) {
            if (d := fields.fieldOfLink(st.file)) return d;
        }
        return fields.fieldOfReexport(path);
    }

    fn splitPath(allocator: std.mem.Allocator, start: ReexportPath): SplitPathResult! {
        let files = std.array_list.Managed(FileId).init(allocator);
        errdefer files.deinit();
        let found_field: u32? = null;
        let at: ReexportPath? = start;
        while (p := at) {
            const st = _.reexport_paths.step(p);
            files.append(st.file)?;
            if (rest := st.rest) {
                if (fields := _.cached_layout_fn(_.ctx, st.file)) {
                    if (field := fields.fieldOfReexport(rest)) { found_field = field; break; }
                }
            }
            at = st.rest;
        }
        return SplitPathResult{ files: move files, field: found_field };
    }

    fn endsOfBinding(binding: ExportBinding): EndsBuf {
        const declaring: FileId? = switch (binding) {
            .Variable v => v.file,
            .Synthetic s => switch (_.synthetic_export_fn(_.ctx, s).module) { .File f => f, else => null },
            else => null,
        };
        if (d := declaring) return EndsBuf{ items: [ d, null ], len: 2 };
        return EndsBuf{ items: [ null, null ], len: 1 };
    }

    fn findReexportOfBinding(file: FileId, name: Atom, binding: ExportBinding, pred: RequestPredicate): (Request?)! {
        const ends = _.endsOfBinding(binding);
        const gv = _.asReexportGraphView();
        return _.reexport_paths.findReexportPassed(&gv, Request{ file: file, name: name }, ends.items[0..ends.len], pred);
    }

    fn findReexportPath(file: FileId, name: Atom, binding: ExportBinding): (ReexportPath?)! {
        const ends = _.endsOfBinding(binding);
        const gv = _.asReexportGraphView();
        return switch (binding) {
            .Variable v => {
                if (v.file.raw == file.raw || !_.hasInstances(v.file)) return null;
                const path_opt = _.reexport_paths.findPathBehind(&gv, Request{ file: file, name: name }, ends.items[0..ends.len], null)?;
                if (p := path_opt) {
                    if (_.reexport_paths.step(p).target.raw == v.file.raw) return p;
                }
                const single: [1]FileId = [ v.file ];
                return _.reexport_paths.internPath(single[0..1]);
            },
            .Namespace ns => switch (ns.module) {
                .File target => if (_.hasInstances(target))
                    _.reexport_paths.findPathBehind(&gv, Request{ file: file, name: name }, ends.items[0..ends.len], target)
                else null,
                else => null,
            },
            else => null,
        };
    }

    fn findPathToModule(allocator: std.mem.Allocator, file: FileId, name: Atom, target: FileId): ((std.array_list.Managed(FileId))?)! {
        let met = std.array_list.Managed(MetEntry).init(allocator);
        defer met.deinit();
        let waiting = std.array_list.Managed(usize).init(allocator);
        defer waiting.deinit();
        let visited = std.AutoHashMap(Request, void).init(allocator);
        defer visited.deinit();
        met.append(MetEntry{ req: Request{ file: file, name: name }, parent: 0 })?;
        waiting.append(0)?;
        while (place := waiting.pop()) {
            const req = met.items[place].req;
            const gop = visited.getOrPut(req)?;
            if (gop.found_existing) continue;
            let re = _.reexportsOfName(allocator, req.file, req.name)?;
            defer re.deinit();
            const reqs_target = if (fields := _.cached_layout_fn(_.ctx, req.file)) fields.fieldOfLink(target) != null else false;
            if (req.file.raw == target.raw || (re.items.len == 0 && reqs_target)) {
                let chain = buildChainFiles(allocator, met.items, place)?;
                errdefer chain.deinit();
                if (chain.items[chain.items.len - 1].raw != target.raw) chain.append(target)?;
                retainWithInstances(_, &chain);
                if (chain.items.len == 0 || chain.items[chain.items.len - 1].raw != target.raw) {
                    chain.deinit();
                    return null;
                }
                return move chain;
            }
            let ri = re.items.len;
            while (ri > 0) {
                ri -= 1;
                met.append(MetEntry{ req: re.items[ri], parent: place })?;
                waiting.append(met.items.len - 1)?;
            }
        }
        return null;
    }

    fn findModuleHolders(allocator: std.mem.Allocator, file: FileId, name: Atom, target: ModuleRef): ((std.array_list.Managed(FileId))?)! {
        let met = std.array_list.Managed(MetEntry).init(allocator);
        defer met.deinit();
        let waiting = std.array_list.Managed(usize).init(allocator);
        defer waiting.deinit();
        let visited = std.AutoHashMap(Request, void).init(allocator);
        defer visited.deinit();
        met.append(MetEntry{ req: Request{ file: file, name: name }, parent: 0 })?;
        waiting.append(0)?;
        while (place := waiting.pop()) {
            const req = met.items[place].req;
            const gop = visited.getOrPut(req)?;
            if (gop.found_existing) continue;
            let re = _.reexportsOfName(allocator, req.file, req.name)?;
            defer re.deinit();
            let hits_target = re.items.len == 0;
            if (!hits_target) {
                for (r of re.items) { if (target.eql(ModuleRef{ File: r.file })) { hits_target = true; break; } }
            }
            const reqs_target = if (fields := _.cached_layout_fn(_.ctx, req.file)) blk: {
                const link = switch (target) { .File tf => fields.fieldOfLink(tf), else => null };
                break :blk (link ?? fields.fieldOfMock(target)) != null;
            } else false;
            if (hits_target && reqs_target) {
                let chain = buildChainFiles(allocator, met.items, place)?;
                retainWithInstances(_, &chain);
                return move chain;
            }
            let ri = re.items.len;
            while (ri > 0) {
                ri -= 1;
                met.append(MetEntry{ req: re.items[ri], parent: place })?;
                waiting.append(met.items.len - 1)?;
            }
        }
        return null;
    }

    fn findPathToHolder(allocator: std.mem.Allocator, file: FileId, name: Atom, holder: FileId): ((std.array_list.Managed(FileId))?)! {
        if (direct := _.findPathToModule(allocator, file, name, holder)?) return move direct;
        let met = std.array_list.Managed(MetEntry).init(allocator);
        defer met.deinit();
        met.append(MetEntry{ req: Request{ file: file, name: name }, parent: 0 })?;
        let place: usize = 0;
        while (place < met.items.len) : (place += 1) {
            const cur = met.items[place].req;
            if (cur.file.raw == holder.raw) {
                let chain = buildChainFiles(allocator, met.items, place)?;
                retainWithInstances(_, &chain);
                return move chain;
            }
            let re = _.reexportsOfName(allocator, cur.file, cur.name)?;
            defer re.deinit();
            for (n of re.items) {
                if (!containsMetFile(met.items, n.file)) met.append(MetEntry{ req: n, parent: place })?;
            }
            for (req of _.requests_of_fn(_.ctx, ModuleRef{ File: cur.file })) {
                if (!req.isStarExport()) continue;
                switch (req.target) {
                    .File nf => {
                        if (!containsMetFile(met.items, nf)) met.append(MetEntry{ req: Request{ file: nf, name: cur.name }, parent: place })?;
                    },
                    else => {},
                }
            }
        }
        return null;
    }
}

struct EndsBuf { items: [2]FileId?, len: usize }
struct MetEntry { req: Request, parent: usize }

fn graphReexportsCallback(ctx: *!?, allocator: std.mem.Allocator, file: FileId, name: Atom): (std.array_list.Managed(Request)) ! std.mem.Allocator.Error {
    const view: *const InstanceGraphView = unsafe { @ptrCast(@alignCast(ctx.?)) };
    return view.reexportsOfName(allocator, file, name);
}

fn graphHasInstancesCallback(ctx: *!?, file: FileId): bool {
    const view: *const InstanceGraphView = unsafe { @ptrCast(@alignCast(ctx.?)) };
    return view.hasInstances(file);
}

fn buildChainFiles(allocator: std.mem.Allocator, met: []const MetEntry, start_place: usize): (std.array_list.Managed(FileId))! {
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    let place = start_place;
    out.append(met[place].req.file)?;
    while (place != 0) {
        place = met[place].parent;
        out.append(met[place].req.file)?;
    }
    std.mem.reverse(FileId, out.items);
    return move out;
}

fn retainWithInstances(view: *const InstanceGraphView, files: *std.array_list.Managed(FileId)) {
    let w: usize = 0;
    for (f of files.items) { if (view.hasInstances(f)) { files.items[w] = f; w += 1; } }
    files.items.len = w;
}

fn containsMetFile(met: []const MetEntry, file: FileId): bool {
    for (m of met) { if (m.req.file.raw == file.raw) return true; }
    return false;
}

fn containsModuleRef(slice: []const ModuleRef, target: ModuleRef): bool {
    for (m of slice) { if (m.eql(target)) return true; }
    return false;
}

fn binarySearchFileId(slice: []const FileId, target: FileId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].raw == target.raw) return true;
        if (slice[mid].raw < target.raw) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn lessU32(_: void, a: u32, b: u32): bool { return a < b; }
fn lessFileId(_: void, a: FileId, b: FileId): bool { return a.raw < b.raw; }

fn sortAndDedupU32(list: *std.array_list.Managed(u32)) {
    std.mem.sort(u32, list.items, {}, lessU32);
    let w: usize = 0;
    for (v of list.items) { if (w == 0 || list.items[w - 1] != v) { list.items[w] = v; w += 1; } }
    list.items.len = w;
}

fn sortAndDedupFileId(list: *std.array_list.Managed(FileId)) {
    std.mem.sort(FileId, list.items, {}, lessFileId);
    let w: usize = 0;
    for (v of list.items) { if (w == 0 || list.items[w - 1].raw != v.raw) { list.items[w] = v; w += 1; } }
    list.items.len = w;
}
