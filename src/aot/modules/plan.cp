// Source: bun-v1.5.0 src/aot/modules/plan.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import spelled_mod from "./spelled_files.cp";
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const FileId = load_proj.FileId;
pub const EntryPoint = load_sources.EntryPoint;
pub const ModuleFailureId = failures_mod.ModuleFailureId;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleKind = interop_mod.ModuleKind;
pub const TextThatSpellsFile = spelled_mod.TextThatSpellsFile;
pub const AnswerMember = bindings_mod.AnswerMember;
pub const CopiedExports = bindings_mod.CopiedExports;
pub const ImportBinding = bindings_mod.ImportBinding;
pub const ModuleExport = bindings_mod.ModuleExport;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const Sym = bindings_mod.Sym;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const ImportEqualsId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const Loader = u8;
const empty_ctx: void = undefined;
const EMPTY_FILE_IDS: [0]FileId = [];
const EMPTY_FN_IDS: [0]FnId = [];
const EMPTY_EXPR_IDS: [0]ExprId = [];
const EMPTY_MODULE_REFS: [0]ModuleRef = [];
const EMPTY_MODULE_EXPORTS: [0]ModuleExport = [];
const EMPTY_CHECKS: [0]CheckPair = [];
const EMPTY_FILE_PAIRS: [0]FilePair = [];
const EMPTY_TEXTS: [0]TextThatSpellsFile = [];
const EMPTY_REQUESTS: [0]PlanModuleRequest = [];
pub struct InnerModuleRef { file: FileId, callback: FnId, }
pub struct ExternalModuleRef {
    importer: FileId,
    specifier: Atom,
    type_attribute: Loader?,
}
pub union(enum) ModuleRef {
    File: FileId,
    Inner: InnerModuleRef,
    /// The facade of a CommonJS module: the synthetic ES module that wraps it so that `import` can load it.
    Facade: FileId,
    Check: FileId,
    Runtime: RuntimeModule,
    External: ExternalModuleRef,
    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .File a => switch (other) { .File b => a.raw == b.raw, else => false },
            .Inner a => switch (other) {
                .Inner b => a.file.raw == b.file.raw && a.callback == b.callback,
                else => false,
            },
            .Facade a => switch (other) { .Facade b => a.raw == b.raw, else => false },
            .Check a => switch (other) { .Check b => a.raw == b.raw, else => false },
            .Runtime a => switch (other) { .Runtime b => a == b, else => false },
            .External a => switch (other) {
                .External b => a.importer.raw == b.importer.raw
                    && a.specifier == b.specifier
                    && a.type_attribute == b.type_attribute,
                else => false,
            },
        };
    }
}
pub enum Shape: u8 {
    EsModule = 0,
    Names = 1,
    Value = 2,
    AsToday = 3,
}
pub struct EvaluateSite {
    target: ModuleRef,
    is_bare: bool,
    records: bool,
}
pub union(enum) Site {
    Evaluate: EvaluateSite,
    AsToday,
}
pub union(enum) View {
    Namespace: ModuleRef,
    Exports: ModuleRef,
    fn moduleOf(): ModuleRef {
        return switch (_) {
            .Namespace m => m,
            .Exports m => m,
        };
    }
}
/// What the build knows of `__esModule`.
pub enum KnownMarker: u8 {
    Present = 0,
    Absent = 1,
}
pub union(enum) Member {
    Variable: SyntheticExportId,
    Copy: SyntheticExportId,
    Binding: Sym,
    Undefined,
    Marker: KnownMarker,
    OnObject,
}
/// What a getter of a module's exports returns where every variable of `holders` is set. It throws elsewhere.
pub struct MemberBehindGetters {
    holders: std.array_list.Managed(Sym),
    member: Member,
    static fn init(allocator: std.mem.Allocator, member: Member): MemberBehindGetters {
        return MemberBehindGetters{
            holders: std.array_list.Managed(Sym).init(allocator),
            member: member,
        };
    }
    ~init() { _.holders.deinit(); }
}
pub struct StoredSite {
    referrer: ModuleRef,
    target: ModuleRef,
    is_bare: bool,
}
pub union(enum) SiteKey {
    Call: ExprId,
    ImportEquals: ImportEqualsId,
    Request: ExprId,
}
pub enum Spelling: u8 {
    WithoutExtension = 0,
    WithOtherExtension = 1,
    AsDirectory = 2,
}
pub enum InnerModuleKind: u8 {
    CommonJs = 0,
    Esm = 1,
}
pub enum ExternalKind: u8 {
    HostValue = 0,
    Other = 1,
}
pub enum PathAlone: u8 {
    Direct = 0,
    Computed = 1,
}
pub struct RangeU32 { start: u32, end: u32, }
pub struct RangeUsize { start: usize, end: usize, }
pub struct FileStmtPair { file: FileId, stmt: StmtId, }
pub struct ModuleAtomKey { module: ModuleRef, name: Atom, }
pub struct CheckPair { export_id: SyntheticExportId, failure: ModuleFailureId, }
pub struct FilePair { first: FileId, second: FileId, }
pub struct FileRun { file: FileId, count: u32, }
pub struct WalkKey { file: FileId, is_read_by_require: bool, }
pub struct InnerEntry { file: FileId, callback: FnId, }
pub struct PlanModuleRequest {
    target: ModuleRef,
    kind_val: ModuleRequestKind,
    completes: bool,
    is_hoisted: bool,
    fn kind(): ModuleRequestKind { return _.kind_val; }
    static fn hoisted_import(target: ModuleRef): PlanModuleRequest {
        return PlanModuleRequest{
            target: target,
            kind_val: .Import,
            completes: false,
            is_hoisted: true,
        };
    }
    static fn require(target: ModuleRef, completes: bool): PlanModuleRequest {
        return PlanModuleRequest{
            target: target,
            kind_val: .Require,
            completes: completes,
            is_hoisted: false,
        };
    }
}
pub union(enum) NamedMember {
    Fixed: Member,
    Binding: ImportBinding,
}
pub struct NamedByCopies {
    all_files: bool,
    files: std.array_list.Managed(ModuleRef),
    static fn init(allocator: std.mem.Allocator): NamedByCopies {
        return NamedByCopies{
            all_files: false,
            files: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }
    ~init() { _.files.deinit(); }
    fn contains(module: ModuleRef): bool {
        if (_.all_files) return true;
        for (m of _.files.items) { if (m.eql(module)) return true; }
        return false;
    }
}
pub struct TestRunPlan {
    may_be_evicted: std.array_list.Managed(ModuleRef),
    is_test_file: std.array_list.Managed(ModuleRef),
    is_reloadable: std.array_list.Managed(ModuleRef),
    static fn init(allocator: std.mem.Allocator): TestRunPlan {
        return TestRunPlan{
            may_be_evicted: std.array_list.Managed(ModuleRef).init(allocator),
            is_test_file: std.array_list.Managed(ModuleRef).init(allocator),
            is_reloadable: std.array_list.Managed(ModuleRef).init(allocator),
        };
    }
    ~init() {
        _.may_be_evicted.deinit(); _.is_test_file.deinit();
        _.is_reloadable.deinit();
    }
}
pub fn is_marked(set: []const ModuleRef, module: ModuleRef): bool {
    for (m of set) { if (m.eql(module)) return true; }
    return false;
}
pub struct ModuleNumbers {
    count: usize,
    inner_entries: std.array_list.Managed(InnerEntry),
    by_module: std.AutoHashMap(ModuleRef, usize),
    static fn init(allocator: std.mem.Allocator, count: usize): ModuleNumbers {
        return ModuleNumbers{
            count: count,
            inner_entries: std.array_list.Managed(InnerEntry).init(allocator),
            by_module: std.AutoHashMap(ModuleRef, usize).init(allocator),
        };
    }
    ~init() {
        _.inner_entries.deinit();
        _.by_module.deinit();
    }
    fn len(): usize { return _.count; }
    fn inner_modules(): []const InnerEntry { return _.inner_entries.items; }
    fn number_of(module: ModuleRef): usize? { return _.by_module.get(module); }
}
pub struct OrderParts {
    numbers: ModuleNumbers,
    component_of: std.array_list.Managed(u32),
    is_code_of_program: std.array_list.Managed(bool),
    is_half: std.array_list.Managed(bool),
    is_required_at_any_time: std.array_list.Managed(bool),
    is_loaded_by_loader: std.array_list.Managed(bool),
    is_required_during_load: std.array_list.Managed(bool),
    may_fail_in_require: std.array_list.Managed(bool),
    is_importable_during_evaluation: std.array_list.Managed(bool),
    is_imported_as_es_module: std.array_list.Managed(bool),
    makes_values_at_load: std.array_list.Managed(bool),
    prefix_roots: std.array_list.Managed(FileId),
    required_prefix_roots: std.array_list.Managed(FileId),
    texts_that_spell_files: std.array_list.Managed(TextThatSpellsFile)?,
    ~init() {
        _.numbers.~init();
        _.component_of.deinit();
        _.is_code_of_program.deinit(); _.is_half.deinit();
        _.is_required_at_any_time.deinit(); _.is_loaded_by_loader.deinit();
        _.is_required_during_load.deinit(); _.may_fail_in_require.deinit();
        _.is_importable_during_evaluation.deinit(); _.is_imported_as_es_module.deinit();
        _.makes_values_at_load.deinit();
        _.prefix_roots.deinit();
        _.required_prefix_roots.deinit();
        if (_.texts_that_spell_files != null) { _.texts_that_spell_files.?.deinit(); }
    }
}
fn lessThanFileId(ctx: void, a: FileId, b: FileId): bool {
    * = ctx;
    return a.raw < b.raw;
}
fn lessThanSym(ctx: void, a: Sym, b: Sym): bool {
    * = ctx;
    if (a.file.raw != b.file.raw) return a.file.raw < b.file.raw;
    return a.id < b.id;
}
fn lessThanFileStmtPair(ctx: void, a: FileStmtPair, b: FileStmtPair): bool {
    * = ctx;
    if (a.file.raw != b.file.raw) return a.file.raw < b.file.raw;
    return a.stmt < b.stmt;
}
fn lessThanWalkKey(ctx: void, a: WalkKey, b: WalkKey): bool {
    * = ctx;
    if (a.file.raw != b.file.raw) return a.file.raw < b.file.raw;
    return (!a.is_read_by_require) && b.is_read_by_require;
}
fn binarySearchFileId(slice: []const FileId, target: FileId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].raw == target.raw) return mid;
        if (slice[mid].raw < target.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchSym(slice: []const Sym, target: Sym): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].file.raw == target.file.raw && slice[mid].id == target.id) return mid;
        if (lessThanSym(empty_ctx, slice[mid], target)) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchFileStmt(slice: []const FileStmtPair, file: FileId, stmt: StmtId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    const target = FileStmtPair{ file: file, stmt: stmt };
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].file.raw == file.raw && slice[mid].stmt == stmt) return mid;
        if (lessThanFileStmtPair(empty_ctx, slice[mid], target)) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchInner(slice: []const InnerEntry, file: FileId, callback: FnId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].file.raw == file.raw && slice[mid].callback == callback) return mid;
        if (slice[mid].file.raw < file.raw || (slice[mid].file.raw == file.raw && slice[mid].callback < callback)) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}
fn binarySearchWalkKey(slice: []const WalkKey, target: WalkKey): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].file.raw == target.file.raw && slice[mid].is_read_by_require == target.is_read_by_require) { return mid; }
        if (lessThanWalkKey(empty_ctx, slice[mid], target)) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn containsFileId(slice: []const FileId, target: FileId): bool {
    for (v of slice) { if (v.raw == target.raw) return true; }
    return false;
}
fn containsRuntimeModule(slice: []const RuntimeModule, target: RuntimeModule): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}
fn containsAtom(slice: []const Atom, target: Atom): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}
fn containsBool(slice: []const bool, target: bool): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}
fn dedupFileIds(list: *std.array_list.Managed(FileId)) {
    std.mem.sort(FileId, list.items, empty_ctx, lessThanFileId);
    let write: usize = 0;
    for (item of list.items) {
        if (write == 0 || list.items[write - 1].raw != item.raw) {
            list.items[write] = item;
            write += 1;
        }
    }
    list.shrinkRetainingCapacity(write);
}
fn dedupSyms(list: *std.array_list.Managed(Sym)) {
    std.mem.sort(Sym, list.items, empty_ctx, lessThanSym);
    let write: usize = 0;
    for (item of list.items) {
        if (write == 0 || !list.items[write - 1].eql(item)) {
            list.items[write] = item;
            write += 1;
        }
    }
    list.shrinkRetainingCapacity(write);
}
fn dedupWalkKeys(list: *std.array_list.Managed(WalkKey)) {
    std.mem.sort(WalkKey, list.items, empty_ctx, lessThanWalkKey);
    let write: usize = 0;
    for (item of list.items) {
        if (write == 0
            || list.items[write - 1].file.raw != item.file.raw
            || list.items[write - 1].is_read_by_require != item.is_read_by_require)
        {
            list.items[write] = item;
            write += 1;
        }
    }
    list.shrinkRetainingCapacity(write);
}
union(enum) TargetsBelow {
    Nothing,
    One: FileId,
    Many,
    fn andWith(other: TargetsBelow): TargetsBelow {
        return switch (_) {
            .Nothing => other,
            .One a => switch (other) {
                .Nothing => _,
                .One b => if (a.raw == b.raw) _ else .Many,
                .Many => .Many,
            },
            .Many => switch (other) {
                .Nothing => _,
                .One, .Many => .Many,
            },
        };
    }
}
/// What lies behind a file, so that no root's walk has to pass a chain of files one by one.
struct WayOfFile {
    targets_below: TargetsBelow,
    /// How many files lie on the shortest way to the one target below, if that is known.
    files_to_target: u32?,
    leads_to_ring: bool,
    imports_file_twice: bool,
    is_imported: bool,
    /// By how many imports of files that are imported themselves.
    imports_by_imported: u32,
    /// The one ES module that the file imports, if the file is on no ring.
    next: FileId?,
    /// How many of the file's imports stand before that one.
    imports_before_next: usize,
    /// The first file behind that chain which leads to other targets, or to the same ones in another order.
    first_stop: FileId,
    /// The first file behind it that imports more than one ES module, and how many files lie in front of that.
    branch: FileRun,
    /// The last file behind it that only the file in front of it imports, and how many files lie in front of that.
    end_of_run: FileRun,
    static fn unconnected(file_idx: u32): WayOfFile {
        const fid = FileId{ raw: file_idx };
        return WayOfFile{
            targets_below: .Nothing,
            files_to_target: null,
            leads_to_ring: false,
            imports_file_twice: false,
            is_imported: false,
            imports_by_imported: 0,
            next: null,
            imports_before_next: 0,
            first_stop: fid,
            branch: FileRun{ file: fid, count: 0 },
            end_of_run: FileRun{ file: fid, count: 0 },
        };
    }
}
struct SccResult {
    ring_of: std.array_list.Managed(u32),
    rings: std.array_list.Managed(std.array_list.Managed(usize)),
    ~init() {
        _.ring_of.deinit();
        for (*r of _.rings.items) { r.deinit(); }
        _.rings.deinit();
    }
}
struct SccFrame { node: usize, edge_idx: usize, }
fn strongly_connected_components(allocator: std.mem.Allocator, edges: []const std.array_list.Managed(u32)): SccResult! {
    const n = edges.len;
    let ring_of = std.array_list.Managed(u32).init(allocator);
    errdefer ring_of.deinit();
    ring_of.appendNTimes(0, n)?;
    let rings = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    errdefer {
        for (*r of rings.items) { r.deinit(); }
        rings.deinit();
    }
    let index_of = std.array_list.Managed(u32).init(allocator);
    defer index_of.deinit();
    index_of.appendNTimes(std.math.maxInt(u32), n)?;
    let lowlink = std.array_list.Managed(u32).init(allocator);
    defer lowlink.deinit();
    lowlink.appendNTimes(0, n)?;
    let on_stack = std.array_list.Managed(bool).init(allocator);
    defer on_stack.deinit();
    on_stack.appendNTimes(false, n)?;
    let tarjan_stack = std.array_list.Managed(usize).init(allocator);
    defer tarjan_stack.deinit();
    let call_stack = std.array_list.Managed(SccFrame).init(allocator);
    defer call_stack.deinit();
    let next_index: u32 = 0;
    let start_node: usize = 0;
    while (start_node < n) : (start_node += 1) {
        if (index_of.items[start_node] != std.math.maxInt(u32)) continue;
        index_of.items[start_node] = next_index;
        lowlink.items[start_node] = next_index;
        next_index += 1;
        tarjan_stack.append(start_node)?;
        on_stack.items[start_node] = true;
        call_stack.append(SccFrame{ node: start_node, edge_idx: 0 })?;
        while (call_stack.items.len > 0) {
            const top_idx = call_stack.items.len - 1;
            const v = call_stack.items[top_idx].node;
            const ei = call_stack.items[top_idx].edge_idx;
            if (ei < edges[v].items.len) {
                call_stack.items[top_idx].edge_idx = ei + 1;
                const w = @as(usize, edges[v].items[ei]);
                if (w >= n) continue;
                if (index_of.items[w] == std.math.maxInt(u32)) {
                    index_of.items[w] = next_index;
                    lowlink.items[w] = next_index;
                    next_index += 1;
                    tarjan_stack.append(w)?;
                    on_stack.items[w] = true;
                    call_stack.append(SccFrame{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[w]) { if (index_of.items[w] < lowlink.items[v]) { lowlink.items[v] = index_of.items[w]; } }
            } else {
                * = call_stack.pop();
                if (call_stack.items.len > 0) {
                    const parent = call_stack.items[call_stack.items.len - 1].node;
                    if (lowlink.items[v] < lowlink.items[parent]) { lowlink.items[parent] = lowlink.items[v]; }
                }
                if (lowlink.items[v] == index_of.items[v]) {
                    const comp_id = @as(u32, @intCast(rings.items.len));
                    let comp = std.array_list.Managed(usize).init(allocator);
                    errdefer comp.deinit();
                    while (tarjan_stack.items.len > 0) {
                        const w = tarjan_stack.pop().?;
                        on_stack.items[w] = false;
                        ring_of.items[w] = comp_id;
                        comp.append(w)?;
                        if (w == v) break;
                    }
                    rings.append(move comp)?;
                }
            }
        }
    }
    return SccResult{ ring_of: move ring_of, rings: move rings };
}
fn find_ways(
    allocator: std.mem.Allocator,
    by_importer: []const std.array_list.Managed(FileId),
    es_modules_by_importer: []const std.array_list.Managed(FileId),
    is_target: []const bool,
    ring_of: []const u32,
    rings_in_order_of_imports: []const std.array_list.Managed(usize),
): std.array_list.Managed(WayOfFile)! {
    let ways = std.array_list.Managed(WayOfFile).init(allocator);
    errdefer ways.deinit();
    let fi: usize = 0;
    while (fi < by_importer.len) : (fi += 1) { ways.append(WayOfFile.unconnected(@as(u32, @intCast(fi))))?; }
    for (es_list of es_modules_by_importer) { for (imported of es_list.items) { ways.items[@as(usize, imported.raw)].is_imported = true; } }
    let importer_idx: usize = 0;
    while (importer_idx < by_importer.len) : (importer_idx += 1) {
        if (ways.items[importer_idx].is_imported) {
            for (file of by_importer[importer_idx].items) { ways.items[@as(usize, file.raw)].imports_by_imported += 1; }
        }
    }
    let distinct = std.array_list.Managed(FileId).init(allocator);
    defer distinct.deinit();
    for (ring_list of rings_in_order_of_imports) {
        const ring = ring_list.items;
        const is_ring = ring.len > 1;
        let below: TargetsBelow = .Nothing;
        let leads_to_ring = is_ring;
        for (r_file of ring) {
            for (imported of by_importer[r_file].items) {
                const imp_idx = @as(usize, imported.raw);
                const contrib: TargetsBelow = if (is_target[imp_idx])
                    TargetsBelow{ One: imported }
                else
                    ways.items[imp_idx].targets_below;
                below = below.andWith(contrib);
                if (ways.items[imp_idx].leads_to_ring) { leads_to_ring = true; }
            }
        }
        for (r_file of ring) {
            distinct.clearRetainingCapacity();
            distinct.appendSlice(by_importer[r_file].items)?;
            dedupFileIds(&distinct);
            ways.items[r_file].targets_below = below;
            ways.items[r_file].leads_to_ring = leads_to_ring;
            ways.items[r_file].imports_file_twice = distinct.items.len != by_importer[r_file].items.len;
        }
        const file = ring[0];
        const file_id = FileId{ raw: @as(u32, @intCast(file)) };
        const imports_itself = containsFileId(es_modules_by_importer[file].items, file_id);
        if (is_ring || imports_itself || by_importer[file].items.len == 0) { continue; }
        switch (below) {
            .One => {
                let all_known = true;
                let min_dist: u32 = std.math.maxInt(u32);
                let any_imp = false;
                for (r_file of ring) {
                    for (imported of by_importer[r_file].items) {
                        any_imp = true;
                        const imp_idx = @as(usize, imported.raw);
                        const dist_opt: u32? = if (is_target[imp_idx]) 0 else ways.items[imp_idx].files_to_target;
                        if (d := dist_opt) {
                            if (d < min_dist) min_dist = d;
                        } else {
                            all_known = false;
                            break;
                        }
                    }
                    if (!all_known) break;
                }
                if (all_known && any_imp) { ways.items[file].files_to_target = min_dist + 1; }
            }
            .Nothing, .Many => {}
        }
        if (es_modules_by_importer[file].items.len != 1) { continue; }
        const next = es_modules_by_importer[file].items[0];
        const way_of_next = ways.items[@as(usize, next.raw)];
        if (by_importer[file].items.len == 1) {
            ways.items[file].branch = FileRun{
                file: way_of_next.branch.file,
                count: way_of_next.branch.count + 1,
            };
            const is_next_on_ring = rings_in_order_of_imports[@as(usize, ring_of[@as(usize, next.raw)])].items.len > 1;
            if (way_of_next.imports_by_imported == 1 && !is_next_on_ring) {
                ways.items[file].end_of_run = FileRun{
                    file: way_of_next.end_of_run.file,
                    count: way_of_next.end_of_run.count + 1,
                };
            }
        }
        if (!ways.items[file].imports_file_twice) {
            ways.items[file].next = next;
            let before_next: usize = 0;
            let bi: usize = 0;
            while (bi < by_importer[file].items.len) : (bi += 1) {
                if (by_importer[file].items[bi].raw == next.raw) {
                    before_next = bi;
                    break;
                }
            }
            ways.items[file].imports_before_next = before_next;
            const stop = way_of_next.first_stop;
            const stop_idx = @as(usize, stop.raw);
            const way_of_stop = ways.items[stop_idx];
            let own_has_any = false;
            for (imp of by_importer[file].items) { if (is_target[@as(usize, imp.raw)]) { own_has_any = true; break; } }
            let leads_to_the_same = !own_has_any;
            if (!leads_to_the_same && way_of_stop.next != null && way_of_stop.imports_before_next == before_next) {
                let i_a: usize = 0;
                let i_b: usize = 0;
                let eq = true;
                while (true) {
                    while (i_a < by_importer[file].items.len && !is_target[@as(usize, by_importer[file].items[i_a].raw)]) { i_a += 1; }
                    while (i_b < by_importer[stop_idx].items.len && !is_target[@as(usize, by_importer[stop_idx].items[i_b].raw)]) { i_b += 1; }
                    const end_a = i_a >= by_importer[file].items.len;
                    const end_b = i_b >= by_importer[stop_idx].items.len;
                    if (end_a && end_b) break;
                    if (end_a != end_b || by_importer[file].items[i_a].raw != by_importer[stop_idx].items[i_b].raw) {
                        eq = false;
                        break;
                    }
                    i_a += 1;
                    i_b += 1;
                }
                leads_to_the_same = eq;
            }
            if (leads_to_the_same) { ways.items[file].first_stop = stop; }
        }
    }
    return ways;
}
struct Chain {
    targets: std.array_list.Managed(FileId),
    /// The file whose walk finds the next targets.
    walked_from: FileId?,
    targets_behind_walk: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): Chain {
        return Chain{
            targets: std.array_list.Managed(FileId).init(allocator),
            walked_from: null,
            targets_behind_walk: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() {
        _.targets.deinit();
        _.targets_behind_walk.deinit();
    }
}
struct Prefix {
    root: FileId,
    is_read_by_require: bool,
    chain: Chain,
    ~init() { _.chain.~init(); }
    fn walk(): WalkKey? {
        if (w := _.chain.walked_from) { return WalkKey{ file: w, is_read_by_require: _.is_read_by_require }; }
        return null;
    }
}
enum LoadState: u8 {
    Unrequested = 0,
    Requested = 1,
    Fetched = 2,
    Made = 3,
    Recorded = 4,
    Quiet = 5,
    Settled = 6,
}
union(enum) LoadJob {
    SettleFetch,
    MakeRecord,
    StoreRecord,
    LoadRequests,
    WakeIn: u32,
}
struct JobEntry { job: LoadJob, file: FileId, }
struct StepsOfFile {
    root_of_state: u32,
    state: LoadState,
    last_walk: u32,
    root_that_loads_it_once: u32,
    root_of_runs: u32,
    runs_of_root: u32,
}
struct LoadSteps {
    root_number: u32,
    walk: u32,
    of_files: std.array_list.Managed(StepsOfFile),
    jobs: std.array_list.Managed(JobEntry),
    next_job: usize,
    jobs_awake: usize,
    to_walk: std.array_list.Managed(FileId),
    walked: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): LoadSteps {
        return LoadSteps{
            root_number: 0,
            walk: 0,
            of_files: std.array_list.Managed(StepsOfFile).init(allocator),
            jobs: std.array_list.Managed(JobEntry).init(allocator),
            next_job: 0,
            jobs_awake: 0,
            to_walk: std.array_list.Managed(FileId).init(allocator),
            walked: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() {
        _.of_files.deinit();
        _.jobs.deinit();
        _.to_walk.deinit();
        _.walked.deinit();
    }
    fn begin(*_, file_count: usize)! {
        _.root_number += 1;
        const untouched = StepsOfFile{
            root_of_state: 0,
            state: .Unrequested,
            last_walk: 0,
            root_that_loads_it_once: 0,
            root_of_runs: 0,
            runs_of_root: 0,
        };
        if (_.of_files.items.len < file_count) {
            _.of_files.appendNTimes(untouched, file_count - _.of_files.items.len)?;
        } else { _.of_files.shrinkRetainingCapacity(file_count); }
        _.jobs.clearRetainingCapacity();
        _.next_job = 0;
        _.jobs_awake = 0;
    }
    fn push(*_, job: LoadJob, file: FileId)! {
        switch (job) {
            .WakeIn => {}
            else => _.jobs_awake += 1,
        }
        _.jobs.append(JobEntry{ job: job, file: file })?;
    }
    /// The next job, or the next file that wakes.
    fn take_job(*_): JobEntry?! {
        if (_.jobs_awake == 0) { _.sleep_until_one_wakes(); }
        while (true) {
            if (_.next_job >= _.jobs.items.len) return null;
            const entry = _.jobs.items[_.next_job];
            _.next_job += 1;
            switch (entry.job) {
                .WakeIn rounds => {
                    if (rounds == 0) return entry;
                    _.jobs.append(JobEntry{ job: LoadJob{ WakeIn: rounds - 1 }, file: entry.file })?;
                }
                else => {
                    _.jobs_awake -= 1;
                    return entry;
                }
            }
        }
    }
    fn sleep_until_one_wakes(*_) {
        let rounds: u32 = std.math.maxInt(u32);
        let i: usize = _.next_job;
        while (i < _.jobs.items.len) : (i += 1) {
            switch (_.jobs.items[i].job) {
                .WakeIn left => { if (left < rounds) rounds = left; }
                else => {}
            }
        }
        i = _.next_job;
        while (i < _.jobs.items.len) : (i += 1) {
            switch (_.jobs.items[i].job) {
                .WakeIn left => { _.jobs.items[i].job = LoadJob{ WakeIn: left - rounds }; }
                else => {}
            }
        }
    }
    fn loads_once(file: FileId): bool { return _.of_files.items[@as(usize, file.raw)].root_that_loads_it_once == _.root_number; }
    fn set_loads_once(*_, file: FileId) { _.of_files.items[@as(usize, file.raw)].root_that_loads_it_once = _.root_number; }
    fn count_run_of_root(*_, end: FileId) {
        const idx = @as(usize, end.raw);
        if (_.of_files.items[idx].root_of_runs != _.root_number) {
            _.of_files.items[idx].root_of_runs = _.root_number;
            _.of_files.items[idx].runs_of_root = 0;
        }
        _.of_files.items[idx].runs_of_root += 1;
    }
    fn runs_of_root(end: FileId): u32 {
        const of_file = _.of_files.items[@as(usize, end.raw)];
        return if (of_file.root_of_runs == _.root_number) of_file.runs_of_root else 0;
    }
    fn state(file: FileId): LoadState {
        const of_file = _.of_files.items[@as(usize, file.raw)];
        return if (of_file.root_of_state == _.root_number) of_file.state else .Unrequested;
    }
    fn set_state(*_, file: FileId, st: LoadState) {
        const idx = @as(usize, file.raw);
        _.of_files.items[idx].root_of_state = _.root_number;
        _.of_files.items[idx].state = st;
    }
    fn take_if_unseen(*_, file: FileId): bool {
        const is_unseen = _.state(file) == .Unrequested;
        _.set_state(file, .Requested);
        return is_unseen;
    }
}
struct ImporterCursor { file_idx: usize, pos: usize, }
struct LinkedFiles {
    allocator: std.mem.Allocator,
    by_importer: std.array_list.Managed(std.array_list.Managed(FileId)),
    es_modules_by_importer: std.array_list.Managed(std.array_list.Managed(FileId)),
    is_target: std.array_list.Managed(bool),
    ways: std.array_list.Managed(WayOfFile),
    ~init() {
        for (*l of _.by_importer.items) { l.deinit(); }
        _.by_importer.deinit();
        for (*l of _.es_modules_by_importer.items) { l.deinit(); }
        _.es_modules_by_importer.deinit();
        _.is_target.deinit(); _.ways.deinit();
    }
    fn follow_chain(root: FileId, is_read_by_require: bool): Chain! {
        let chain = Chain.init(_.allocator);
        errdefer chain.~init();
        let file = _.ways.items[@as(usize, root.raw)].first_stop;
        while (true) {
            const fidx = @as(usize, file.raw);
            const way = _.ways.items[fidx];
            switch (way.targets_below) {
                .Nothing => break,
                .One target => {
                    chain.targets.append(target)?;
                    break;
                }
                .Many => {}
            }
            if (way.next == null) {
                chain.walked_from = file;
                break;
            }
            const next = way.next.?;
            const imported = _.by_importer.items[fidx].items;
            const split_at = if (is_read_by_require) imported.len else way.imports_before_next;
            let bi: usize = 0;
            while (bi < split_at) : (bi += 1) {
                const it = imported[bi];
                if (_.is_target.items[@as(usize, it.raw)]) { chain.targets.append(it)?; }
            }
            let ri: usize = imported.len;
            while (ri > split_at) {
                ri -= 1;
                const it = imported[ri];
                if (_.is_target.items[@as(usize, it.raw)]) { chain.targets_behind_walk.append(it)?; }
            }
            file = _.ways.items[@as(usize, next.raw)].first_stop;
        }
        std.mem.reverse(FileId, chain.targets_behind_walk.items);
        let listed = std.AutoHashMap(u32, void).init(_.allocator);
        defer listed.deinit();
        let write: usize = 0;
        for (target of chain.targets.items) {
            const gop = listed.getOrPut(target.raw)?;
            if (!gop.found_existing) {
                chain.targets.items[write] = target;
                write += 1;
            }
        }
        chain.targets.shrinkRetainingCapacity(write);
        return chain;
    }
    fn list_targets_below(start: FileId, is_read_by_require: bool, steps: *LoadSteps): std.array_list.Managed(FileId)! {
        if (!is_read_by_require) { return _.list_targets_in_order_of_imports(start, steps); }
        if (_.ways.items[@as(usize, start.raw)].leads_to_ring) { return _.list_targets_by_level(start, steps); }
        const target_count = _.count_targets_below(start, steps)?;
        return _.list_targets_as_require_makes_them(start, target_count, steps);
    }
    fn count_targets_below(start: FileId, steps: *LoadSteps): usize! {
        steps.begin(_.by_importer.items.len)?;
        let count: usize = 0;
        let importers = std.array_list.Managed(FileId).init(_.allocator);
        defer importers.deinit();
        importers.append(start)?;
        while (importers.items.len > 0) {
            const importer = importers.pop().?;
            for (imported of _.by_importer.items[@as(usize, importer.raw)].items) {
                const imp_idx = @as(usize, imported.raw);
                const way = _.ways.items[imp_idx];
                if (_.is_target.items[imp_idx]) {
                    if (steps.take_if_unseen(imported)) count += 1;
                } else switch (way.targets_below) {
                    .One target => { if (steps.take_if_unseen(target)) count += 1; }
                    .Nothing, .Many => { if (steps.take_if_unseen(way.branch.file)) { importers.append(way.branch.file)?; } }
                }
            }
        }
        return count;
    }
    fn list_targets_in_order_of_imports(start: FileId, steps: *LoadSteps): std.array_list.Managed(FileId)! {
        steps.begin(_.by_importer.items.len)?;
        let found = std.array_list.Managed(FileId).init(_.allocator);
        errdefer found.deinit();
        * = steps.take_if_unseen(start);
        let importers = std.array_list.Managed(ImporterCursor).init(_.allocator);
        defer importers.deinit();
        importers.append(ImporterCursor{ file_idx: @as(usize, start.raw), pos: 0 })?;
        while (importers.items.len > 0) {
            const top_i = importers.items.len - 1;
            const cur_file = importers.items[top_i].file_idx;
            const cur_pos = importers.items[top_i].pos;
            const slice = _.by_importer.items[cur_file].items;
            if (cur_pos >= slice.len) {
                * = importers.pop();
                continue;
            }
            const file = slice[cur_pos];
            importers.items[top_i].pos = cur_pos + 1;
            if (!steps.take_if_unseen(file)) continue;
            const fidx = @as(usize, file.raw);
            if (_.is_target.items[fidx]) {
                found.append(file)?;
                continue;
            }
            const way = _.ways.items[fidx];
            const behind = switch (way.targets_below) {
                .One target => target,
                .Nothing, .Many => way.branch.file,
            };
            if (behind.raw != file.raw && !steps.take_if_unseen(behind)) continue;
            const bidx = @as(usize, behind.raw);
            if (_.is_target.items[bidx]) {
                found.append(behind)?;
                continue;
            }
            importers.append(ImporterCursor{ file_idx: bidx, pos: 0 })?;
        }
        return found;
    }
    fn list_targets_by_level(start: FileId, steps: *LoadSteps): std.array_list.Managed(FileId)! {
        steps.begin(_.by_importer.items.len)?;
        let found = std.array_list.Managed(FileId).init(_.allocator);
        errdefer found.deinit();
        * = steps.take_if_unseen(start);
        steps.push(.LoadRequests, start)?;
        while (true) {
            const entry_opt = steps.take_job()?;
            if (entry_opt == null) break;
            const entry = entry_opt.?;
            let single_buf: [1]FileId = [ entry.file ];
            const reached: []const FileId = switch (entry.job) {
                .WakeIn => single_buf[0..1],
                else => _.by_importer.items[@as(usize, entry.file.raw)].items,
            };
            for (file of reached) {
                if (!steps.take_if_unseen(file)) continue;
                const fidx = @as(usize, file.raw);
                if (_.is_target.items[fidx]) {
                    found.append(file)?;
                    continue;
                }
                const way = _.ways.items[fidx];
                let behind = way.branch.file;
                let files = way.branch.count;
                switch (way.targets_below) {
                    .One target => {
                        if (ft := way.files_to_target) {
                            behind = target;
                            files = ft;
                        }
                    }
                    .Nothing, .Many => {}
                }
                if (files == 0) {
                    steps.push(.LoadRequests, file)?;
                } else { steps.push(LoadJob{ WakeIn: files - 1 }, behind)?; }
            }
        }
        return found;
    }
    fn list_targets_as_require_makes_them(root: FileId, target_count: usize, steps: *LoadSteps): std.array_list.Managed(FileId)! {
        steps.begin(_.by_importer.items.len)?;
        let made = std.array_list.Managed(FileId).init(_.allocator);
        errdefer made.deinit();
        steps.push(.LoadRequests, root)?;
        steps.set_state(root, .Recorded);
        const root_idx = @as(usize, root.raw);
        if (!_.ways.items[root_idx].imports_file_twice) { steps.set_loads_once(root); }
        for (imported of _.es_modules_by_importer.items[root_idx].items) {
            steps.count_run_of_root(_.ways.items[@as(usize, imported.raw)].end_of_run.file);
        }
        while (made.items.len < target_count) {
            const entry_opt = steps.take_job()?;
            if (entry_opt == null) break;
            const entry = entry_opt.?;
            const file = entry.file;
            const st = steps.state(file);
            switch (entry.job) {
                .WakeIn => {
                    steps.set_state(file, .Recorded);
                    _.walk_stored_modules(root, file, steps, &made)?;
                }
                .SettleFetch => {
                    if (st == .Requested) {
                        steps.set_state(file, .Fetched);
                        steps.push(.MakeRecord, file)?;
                    }
                }
                .MakeRecord => {
                    if (st == .Fetched) {
                        steps.set_state(file, .Made);
                        if (_.is_target.items[@as(usize, file.raw)]) { made.append(file)?; }
                        steps.push(.StoreRecord, file)?;
                    }
                }
                .StoreRecord => {
                    if (st == .Made) {
                        steps.set_state(file, .Recorded);
                        if (!_.is_target.items[@as(usize, file.raw)]) { steps.push(.LoadRequests, file)?; }
                    }
                }
                .LoadRequests => { if (st == .Recorded || st == .Quiet) { _.walk_stored_modules(root, file, steps, &made)?; } }
            }
        }
        return made;
    }
    /// Requests `file`, which `importer` is the first to request.
    fn request(root: FileId, importer: FileId, file: FileId, steps: *LoadSteps)! {
        const JOBS_OF_LOAD: u32 = 4;
        const fidx = @as(usize, file.raw);
        const way = _.ways.items[fidx];
        const importer_is_counted: u32 = if (_.ways.items[@as(usize, importer.raw)].is_imported) 1 else 0;
        if (!_.is_target.items[fidx]
            && steps.loads_once(importer)
            && way.imports_by_imported == importer_is_counted)
        {
            const end = way.end_of_run.file;
            const files = way.end_of_run.count;
            const limit: u32 = if (importer.raw == root.raw) 1 else 0;
            const is_run_free = steps.runs_of_root(end) <= limit;
            if (files > 0 && is_run_free) {
                steps.set_loads_once(end);
                steps.push(LoadJob{ WakeIn: JOBS_OF_LOAD * (files + 1) - 1 }, end)?;
                return;
            }
            steps.set_loads_once(file);
        }
        steps.set_state(file, .Requested);
        steps.push(.SettleFetch, file)?;
    }
    fn walk_stored_modules(root: FileId, start: FileId, steps: *LoadSteps, made: *std.array_list.Managed(FileId))! {
        steps.walk += 1;
        const walk = steps.walk;
        let is_all_recorded = true;
        steps.to_walk.append(start)?;
        while (steps.to_walk.items.len > 0) {
            const importer = steps.to_walk.pop().?;
            const imp_idx = @as(usize, importer.raw);
            if (steps.of_files.items[imp_idx].last_walk == walk) continue;
            steps.of_files.items[imp_idx].last_walk = walk;
            steps.walked.append(importer)?;
            if (steps.of_files.items[imp_idx].state == .Quiet) {
                for (target of _.es_modules_by_importer.items[imp_idx].items) {
                    const of_target = steps.of_files.items[@as(usize, target.raw)];
                    if (of_target.last_walk != walk && of_target.state != .Settled) { steps.to_walk.append(target)?; }
                }
                continue;
            }
            let is_quiet = true;
            for (target of _.by_importer.items[imp_idx].items) {
                const st = steps.state(target);
                const tidx = @as(usize, target.raw);
                switch (st) {
                    .Unrequested => {
                        _.request(root, importer, target, steps)?;
                        is_quiet = false;
                    }
                    .Requested => {
                        steps.set_state(target, .Fetched);
                        steps.push(.MakeRecord, target)?;
                        is_quiet = false;
                    }
                    .Fetched, .Made => {
                        steps.set_state(target, .Recorded);
                        if (!_.is_target.items[tidx]) {
                            steps.push(.LoadRequests, target)?;
                            steps.to_walk.append(target)?;
                        } else if (st == .Fetched) { made.append(target)?; }
                    }
                    .Recorded, .Quiet => { if (!_.is_target.items[tidx]) { steps.to_walk.append(target)?; } }
                    .Settled => {}
                }
            }
            if (is_quiet) { steps.set_state(importer, .Quiet); }
            is_all_recorded = is_all_recorded && is_quiet;
        }
        if (is_all_recorded) { for (w of steps.walked.items) { steps.set_state(w, .Settled); } }
        steps.walked.clearRetainingCapacity();
    }
}
fn find_files_that_lead_to(
    allocator: std.mem.Allocator,
    targets: []const FileId,
    imports: []const FilePair,
    file_count: usize,
): std.array_list.Managed(bool)! {
    let leads_there = std.array_list.Managed(bool).init(allocator);
    errdefer leads_there.deinit();
    leads_there.appendNTimes(false, file_count)?;
    if (targets.len == 0) return leads_there;
    let bounds = std.array_list.Managed(u32).init(allocator);
    defer bounds.deinit();
    bounds.appendNTimes(0, file_count + 1)?;
    for (imp of imports) { bounds.items[@as(usize, imp.first.raw)] += 1; }
    let end: u32 = 0;
    for (*b of bounds.items) {
        end += b.*;
        b.* = end;
    }
    let importers = std.array_list.Managed(FileId).init(allocator);
    defer importers.deinit();
    importers.appendNTimes(FileId{ raw: 0 }, imports.len)?;
    for (imp of imports) {
        const idx = @as(usize, imp.first.raw);
        bounds.items[idx] -= 1;
        importers.items[@as(usize, bounds.items[idx])] = imp.second;
    }
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    pending.appendSlice(targets)?;
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        const fidx = @as(usize, file.raw);
        if (leads_there.items[fidx]) continue;
        leads_there.items[fidx] = true;
        const first = @as(usize, bounds.items[fidx]);
        const finish = @as(usize, bounds.items[fidx + 1]);
        pending.appendSlice(importers.items[first..finish])?;
    }
    return leads_there;
}
pub enum PlanStage: u8 {
    Open = 0,
    HoldersSettled = 1,
    Finished = 2,
    fn maxWith(other: PlanStage): PlanStage { return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other; }
}
pub struct Plan {
    allocator: std.mem.Allocator,
    order: OrderParts,
    inner_callbacks: std.array_list.Managed(FnId),
    keeps_module_object: std.array_list.Managed(bool),
    reaches_module_objects: std.array_list.Managed(bool),
    exposes_global_object: std.array_list.Managed(bool),
    is_found_by_name: std.array_list.Managed(bool),
    is_every_require_seen: bool,
    is_namespace_seen: std.array_list.Managed(bool),
    is_marker_stored: std.array_list.Managed(bool),
    is_imported_as_namespace: std.array_list.Managed(bool),
    externals_imported_as_namespace: std.array_list.Managed(ModuleRef),
    externals_named_by_mocks: std.array_list.Managed(ModuleRef),
    absent_modules: std.array_list.Managed(ModuleRef),
    test_files_that_ask_loader: std.array_list.Managed(FileId),
    may_be_mocked: std.array_list.Managed(bool),
    is_named_by_mock: std.array_list.Managed(bool),
    is_any_module_named_by_mock: bool,
    /// The files whose mocks all have known names, with the names.
    names_of_mocks: std.AutoHashMap(FileId, std.array_list.Managed(Atom)),
    spied_names: std.AutoHashMap(Atom, void),
    runtime_modules_named_by_mocks: std.array_list.Managed(RuntimeModule),
    names_without_code_that_mocks_give: std.array_list.Managed(Atom),
    files_with_late_stars: std.array_list.Managed(FileId),
    mocked_runtime_modules: std.array_list.Managed(RuntimeModule),
    may_mock_every_module: bool,
    /// The files that a mock names and that lie on no cycle of loads, where originals of mocks may run.
    runs_as_original: std.array_list.Managed(bool)?,
    exposed_runtime_modules: std.array_list.Managed(RuntimeModule),
    exposes_all_runtime_modules: bool,
    runs_tests: bool,
    is_imported_without_extension: std.array_list.Managed(bool),
    is_imported_with_other_extension: std.array_list.Managed(bool),
    is_imported_as_directory: std.array_list.Managed(bool),
    may_evict_every_module: bool,
    named_by_copies: NamedByCopies,
    reaches_entries_of_cache: bool?,
    library_modules_stored_in_cache: std.array_list.Managed(RuntimeModule),
    asks_loader_functions: bool,
    is_closed_world: bool,
    computed_names_ask_loader_functions: bool,
    answers_for_names_itself: bool,
    lists_names_of_statements: bool,
    may_be_reevaluated: std.array_list.Managed(bool),
    has_es_module_that_runs_again: std.array_list.Managed(bool),
    replaced_variables: std.array_list.Managed(Sym),
    functions_given_namespaces: std.array_list.Managed(Sym)?,
    makers_of_imported_requires: std.array_list.Managed(FileId),
    erased_statements: std.array_list.Managed(FileStmtPair),
    named_members: std.AutoHashMap(ModuleAtomKey, NamedMember),
    variables: std.AutoHashMap(ModuleAtomKey, SyntheticExportId),
    inner_requests: std.array_list.Managed(std.array_list.Managed(PlanModuleRequest)),
    final_requests: std.array_list.Managed(PlanModuleRequest),
    final_ranges: std.AutoHashMap(ModuleRef, RangeU32),
    final_checks: std.AutoHashMap(FileId, std.array_list.Managed(CheckPair)),
    stage: PlanStage,
    test_run: TestRunPlan,
    static fn init(allocator: std.mem.Allocator, move order: OrderParts, move erased_statements: std.array_list.Managed(FileStmtPair)): Plan! {
        let erased_list = move erased_statements;
        std.mem.sort(FileStmtPair, erased_list.items, empty_ctx, lessThanFileStmtPair);
        const n = order.numbers.len();
        let v_inner_callbacks = std.array_list.Managed(FnId).init(allocator);
        errdefer v_inner_callbacks.deinit();
        for (entry of order.numbers.inner_modules()) { v_inner_callbacks.append(entry.callback)?; }
        let v_keeps_module_object = std.array_list.Managed(bool).init(allocator);
        v_keeps_module_object.appendNTimes(false, n)?;
        let v_reaches_module_objects = std.array_list.Managed(bool).init(allocator);
        v_reaches_module_objects.appendNTimes(false, n)?;
        let v_exposes_global_object = std.array_list.Managed(bool).init(allocator);
        v_exposes_global_object.appendNTimes(false, n)?;
        let v_is_found_by_name = std.array_list.Managed(bool).init(allocator);
        v_is_found_by_name.appendNTimes(false, n)?;
        let v_is_namespace_seen = std.array_list.Managed(bool).init(allocator);
        v_is_namespace_seen.appendNTimes(false, n)?;
        let v_is_marker_stored = std.array_list.Managed(bool).init(allocator);
        v_is_marker_stored.appendNTimes(false, n)?;
        let v_is_imported_as_namespace = std.array_list.Managed(bool).init(allocator);
        v_is_imported_as_namespace.appendNTimes(false, n)?;
        let v_may_be_mocked = std.array_list.Managed(bool).init(allocator);
        v_may_be_mocked.appendNTimes(false, n)?;
        let v_is_named_by_mock = std.array_list.Managed(bool).init(allocator);
        v_is_named_by_mock.appendNTimes(false, n)?;
        let v_is_imported_without_extension = std.array_list.Managed(bool).init(allocator);
        v_is_imported_without_extension.appendNTimes(false, n)?;
        let v_is_imported_with_other_extension = std.array_list.Managed(bool).init(allocator);
        v_is_imported_with_other_extension.appendNTimes(false, n)?;
        let v_is_imported_as_directory = std.array_list.Managed(bool).init(allocator);
        v_is_imported_as_directory.appendNTimes(false, n)?;
        let v_may_be_reevaluated = std.array_list.Managed(bool).init(allocator);
        v_may_be_reevaluated.appendNTimes(false, n)?;
        let v_has_es_module_that_runs_again = std.array_list.Managed(bool).init(allocator);
        v_has_es_module_that_runs_again.appendNTimes(false, n)?;
        return Plan{
            allocator: allocator,
            order: move order,
            inner_callbacks: move v_inner_callbacks,
            keeps_module_object: move v_keeps_module_object,
            reaches_module_objects: move v_reaches_module_objects,
            exposes_global_object: move v_exposes_global_object,
            is_found_by_name: move v_is_found_by_name,
            is_every_require_seen: false,
            is_namespace_seen: move v_is_namespace_seen,
            is_marker_stored: move v_is_marker_stored,
            is_imported_as_namespace: move v_is_imported_as_namespace,
            externals_imported_as_namespace: std.array_list.Managed(ModuleRef).init(allocator),
            externals_named_by_mocks: std.array_list.Managed(ModuleRef).init(allocator),
            absent_modules: std.array_list.Managed(ModuleRef).init(allocator),
            test_files_that_ask_loader: std.array_list.Managed(FileId).init(allocator),
            may_be_mocked: move v_may_be_mocked,
            is_named_by_mock: move v_is_named_by_mock,
            is_any_module_named_by_mock: false,
            names_of_mocks: std.AutoHashMap(FileId, std.array_list.Managed(Atom)).init(allocator),
            spied_names: std.AutoHashMap(Atom, void).init(allocator),
            runtime_modules_named_by_mocks: std.array_list.Managed(RuntimeModule).init(allocator),
            names_without_code_that_mocks_give: std.array_list.Managed(Atom).init(allocator),
            files_with_late_stars: std.array_list.Managed(FileId).init(allocator),
            mocked_runtime_modules: std.array_list.Managed(RuntimeModule).init(allocator),
            may_mock_every_module: false,
            runs_as_original: null,
            exposed_runtime_modules: std.array_list.Managed(RuntimeModule).init(allocator),
            exposes_all_runtime_modules: false,
            runs_tests: false,
            is_imported_without_extension: move v_is_imported_without_extension,
            is_imported_with_other_extension: move v_is_imported_with_other_extension,
            is_imported_as_directory: move v_is_imported_as_directory,
            may_evict_every_module: false,
            named_by_copies: NamedByCopies.init(allocator),
            reaches_entries_of_cache: null,
            library_modules_stored_in_cache: std.array_list.Managed(RuntimeModule).init(allocator),
            asks_loader_functions: false,
            is_closed_world: false,
            computed_names_ask_loader_functions: false,
            answers_for_names_itself: false,
            lists_names_of_statements: false,
            may_be_reevaluated: move v_may_be_reevaluated,
            has_es_module_that_runs_again: move v_has_es_module_that_runs_again,
            replaced_variables: std.array_list.Managed(Sym).init(allocator),
            functions_given_namespaces: null,
            makers_of_imported_requires: std.array_list.Managed(FileId).init(allocator),
            erased_statements: move erased_list,
            named_members: std.AutoHashMap(ModuleAtomKey, NamedMember).init(allocator),
            variables: std.AutoHashMap(ModuleAtomKey, SyntheticExportId).init(allocator),
            inner_requests: std.array_list.Managed(std.array_list.Managed(PlanModuleRequest)).init(allocator),
            final_requests: std.array_list.Managed(PlanModuleRequest).init(allocator),
            final_ranges: std.AutoHashMap(ModuleRef, RangeU32).init(allocator),
            final_checks: std.AutoHashMap(FileId, std.array_list.Managed(CheckPair)).init(allocator),
            stage: .Open,
            test_run: TestRunPlan.init(allocator),
        };
    }
    ~init() {
        _.order.~init();
        _.inner_callbacks.deinit();
        _.keeps_module_object.deinit(); _.reaches_module_objects.deinit();
        _.exposes_global_object.deinit(); _.is_found_by_name.deinit();
        _.is_namespace_seen.deinit(); _.is_marker_stored.deinit();
        _.is_imported_as_namespace.deinit(); _.externals_imported_as_namespace.deinit();
        _.externals_named_by_mocks.deinit();
        _.absent_modules.deinit();
        _.test_files_that_ask_loader.deinit();
        _.may_be_mocked.deinit(); _.is_named_by_mock.deinit();
        let nom_it = _.names_of_mocks.valueIterator();
        while (v := nom_it.next()) { v.deinit(); }
        _.names_of_mocks.deinit();
        _.spied_names.deinit();
        _.runtime_modules_named_by_mocks.deinit();
        _.names_without_code_that_mocks_give.deinit();
        _.files_with_late_stars.deinit();
        _.mocked_runtime_modules.deinit();
        if (_.runs_as_original != null) { _.runs_as_original.?.deinit(); }
        _.exposed_runtime_modules.deinit();
        _.is_imported_without_extension.deinit(); _.is_imported_with_other_extension.deinit();
        _.is_imported_as_directory.deinit();
        _.named_by_copies.~init();
        _.library_modules_stored_in_cache.deinit();
        _.may_be_reevaluated.deinit(); _.has_es_module_that_runs_again.deinit();
        _.replaced_variables.deinit();
        if (_.functions_given_namespaces != null) { _.functions_given_namespaces.?.deinit(); }
        _.makers_of_imported_requires.deinit();
        _.erased_statements.deinit();
        _.named_members.deinit();
        _.variables.deinit();
        for (*req_list of _.inner_requests.items) { req_list.deinit(); }
        _.inner_requests.deinit();
        _.final_requests.deinit();
        _.final_ranges.deinit();
        let fc_it = _.final_checks.valueIterator();
        while (v := fc_it.next()) { v.deinit(); }
        _.final_checks.deinit();
        _.test_run.~init();
    }
    fn reopen(*_) { _.stage = .Open; }
    fn has(set: []const bool, module: ModuleRef): bool {
        if (number := _.order.numbers.number_of(module)) { return set[number]; }
        return false;
    }
    fn mark(set: *std.array_list.Managed(bool), module: ModuleRef) { if (number := _.order.numbers.number_of(module)) { set.items[number] = true; } }
    fn set_marker_is_stored(*_, module: ModuleRef) { if (number := _.order.numbers.number_of(module)) { _.is_marker_stored.items[number] = true; } }
    fn set_is_imported_as_namespace(*_, module: ModuleRef)! {
        if (number := _.order.numbers.number_of(module)) { _.is_imported_as_namespace.items[number] = true; }
        switch (module) {
            .External => _.externals_imported_as_namespace.append(module)?,
            else => {}
        }
    }
    fn set_may_be_mocked(*_, module: ModuleRef)! {
        switch (module) {
            .Runtime rt => _.mocked_runtime_modules.append(rt)?,
            else => { if (number := _.order.numbers.number_of(module)) { _.may_be_mocked.items[number] = true; } }
        }
    }
    fn set_is_named_by_mock(*_, module: ModuleRef)! {
        _.is_any_module_named_by_mock = true;
        switch (module) {
            .Runtime rt => {
                if (!containsRuntimeModule(_.runtime_modules_named_by_mocks.items, rt)) { _.runtime_modules_named_by_mocks.append(rt)?; }
            }
            .External => _.externals_named_by_mocks.append(module)?,
            else => { if (number := _.order.numbers.number_of(module)) { _.is_named_by_mock.items[number] = true; } }
        }
    }
    fn set_absent_modules(*_, move modules: std.array_list.Managed(ModuleRef)) {
        _.absent_modules.deinit();
        _.absent_modules = move modules;
    }
    fn set_test_files_that_ask_loader(*_, move files: std.array_list.Managed(FileId)) {
        _.test_files_that_ask_loader.deinit();
        _.test_files_that_ask_loader = move files;
    }
    fn set_names_of_mocks(*_, mocked: auto)! {
        let old_it = _.names_of_mocks.valueIterator();
        while (v := old_it.next()) { v.deinit(); }
        _.names_of_mocks.clearRetainingCapacity();
        let nom_it = mocked.names().iterator();
        while (entry := nom_it.next()) {
            let copy = std.array_list.Managed(Atom).init(_.allocator);
            errdefer copy.deinit();
            copy.appendSlice(entry.value_ptr.items)?;
            _.names_of_mocks.put(entry.key_ptr.*, move copy)?;
        }
        _.spied_names.clearRetainingCapacity();
        let sp_it = mocked.spied_names().keyIterator();
        while (k := sp_it.next()) { _.spied_names.put(k.*, {})?; }
    }
    fn expose_runtime_module(*_, module: RuntimeModule)! {
        if (!containsRuntimeModule(_.exposed_runtime_modules.items, module)) { _.exposed_runtime_modules.append(module)?; }
    }
    fn expose_all_runtime_modules(*_) { _.exposes_all_runtime_modules = true; }
    fn set_runs_tests(*_) { _.runs_tests = true; }
    fn set_is_imported_by_alias(*_, module: ModuleRef, spelling: Spelling) {
        if (number := _.order.numbers.number_of(module)) {
            switch (spelling) {
                .WithoutExtension => _.is_imported_without_extension.items[number] = true,
                .WithOtherExtension => _.is_imported_with_other_extension.items[number] = true,
                .AsDirectory => _.is_imported_as_directory.items[number] = true,
            }
        }
    }
    fn set_may_be_reevaluated(*_, module: ModuleRef, is_es_module: bool) {
        if (number := _.order.numbers.number_of(module)) {
            _.may_be_reevaluated.items[number] = true;
            if (is_es_module) {
                const component = _.order.component_of.items[number];
                _.has_es_module_that_runs_again.items[@as(usize, component)] = true;
            }
        }
    }
    fn set_every_module_may_be_evicted(*_) { _.may_evict_every_module = true; }
    fn set_reaches_entries_of_cache(*_, reaches: bool) { _.reaches_entries_of_cache = reaches; }
    fn set_library_modules_stored_in_cache(*_, modules: []const RuntimeModule)! {
        _.library_modules_stored_in_cache.clearRetainingCapacity();
        _.library_modules_stored_in_cache.appendSlice(modules)?;
    }
    fn set_every_module_may_be_mocked(*_) { _.may_mock_every_module = true; }
    fn set_originals_beside_mocks_may_run(*_, move runs_as_original: std.array_list.Managed(bool)) {
        if (_.runs_as_original != null) { _.runs_as_original.?.deinit(); }
        _.runs_as_original = move runs_as_original;
    }
    fn set_files_with_late_stars(*_, move files: std.array_list.Managed(FileId)) {
        _.files_with_late_stars.deinit();
        _.files_with_late_stars = move files;
    }
    fn set_names_without_code_that_mocks_give(*_, names: []const Atom)! {
        for (name of names) {
            if (!containsAtom(_.names_without_code_that_mocks_give.items, name)) { _.names_without_code_that_mocks_give.append(name)?; }
        }
    }
    fn set_replaced_variables(*_, move variables: std.array_list.Managed(Sym)) {
        let vars = move variables;
        dedupSyms(&vars);
        _.replaced_variables.deinit();
        _.replaced_variables = move vars;
    }
    fn set_makers_of_imported_requires(*_, move makers: std.array_list.Managed(FileId)) {
        let m = move makers;
        dedupFileIds(&m);
        _.makers_of_imported_requires.deinit();
        _.makers_of_imported_requires = move m;
    }
    fn inner_modules(): []const InnerEntry { return _.order.numbers.inner_modules(); }
    fn inner_modules_of(file: FileId): RangeUsize {
        const inner = _.order.numbers.inner_modules();
        let start: usize = 0;
        let hi: usize = inner.len;
        while (start < hi) {
            const mid = start + (hi - start) / 2;
            if (inner[mid].file.raw < file.raw) { start = mid + 1; } else { hi = mid; }
        }
        let end: usize = start;
        let hi2: usize = inner.len;
        while (end < hi2) {
            const mid = end + (hi2 - end) / 2;
            if (inner[mid].file.raw <= file.raw) { end = mid + 1; } else { hi2 = mid; }
        }
        return RangeUsize{ start: start, end: end };
    }
    fn inner_callbacks_of(file: FileId): []const FnId {
        const r = _.inner_modules_of(file);
        return _.inner_callbacks.items[r.start..r.end];
    }
}
pub struct HolderPair { call: ExprId, copy: CopiedExports, }
pub struct DestructuredHolderItem { holder: ExprId, module: ModuleRef, }
pub struct MissingCheckResult { root: FileId, module: ModuleRef, }
pub struct PrefixOutput {
    root: FileId,
    facades: std.array_list.Managed(ModuleRef),
    ~init() { _.facades.deinit(); }
}
pub struct SettledRequests {
    requests: std.array_list.Managed(PlanModuleRequest),
    ranges: std.AutoHashMap(ModuleRef, RangeU32),
    ~init() {
        _.requests.deinit();
        _.ranges.deinit();
    }
}
pub fn shape(graph: auto, module: ModuleRef): Shape {
    switch (module) {
        .File file => {
            if (!is_code_of_program(graph, module)) return .AsToday;
            return switch (graph.kind(file)) {
                .SourceText => .EsModule,
                .CommonJs => graph.commonjs().shape(module),
                else => .AsToday,
            };
        }
        .Inner inner => {
            if (!is_code_of_program(graph, module)) return .AsToday;
            if (found := graph.wrapped().of_callback(inner.file, inner.callback)) {
                return switch (found.kind) {
                    .Esm => .EsModule,
                    .CommonJs => graph.commonjs().shape(module),
                };
            }
            return .AsToday;
        }
        .Facade, .Check => return .EsModule,
        .Runtime, .External => return .AsToday,
    }
}
pub fn is_code_of_program(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.order.is_code_of_program.items, module); }
pub fn stored_site(graph: auto, file: FileId, call: ExprId): Site? {
    if (s := graph.find_stored_site(file, SiteKey{ Call: call })) { return finish_site(graph, s); }
    return null;
}
/// The module that the function evaluates which the call makes.
pub fn requested_module(graph: auto, file: FileId, call: ExprId): Site? {
    if (s := graph.find_stored_site(file, SiteKey{ Request: call })) { return finish_site(graph, s); }
    return null;
}
/// The module around a call that evaluates a module, or that makes a function that does.
pub fn find_referrer(graph: auto, file: FileId, call: ExprId): ModuleRef? {
    if (s := graph.find_stored_site(file, SiteKey{ Call: call })) { return s.referrer; }
    if (s := graph.find_stored_site(file, SiteKey{ Request: call })) { return s.referrer; }
    return null;
}
/// The module around the call that makes such a function.
pub fn find_requester(graph: auto, file: FileId, call: ExprId): ModuleRef? {
    if (s := graph.find_stored_site(file, SiteKey{ Request: call })) { return s.referrer; }
    return null;
}
pub fn site(graph: auto, file: FileId, call: ExprId): Site? {
    if (s := stored_site(graph, file, call)) return s;
    const fidx = @as(usize, file.raw);
    if (fidx >= graph.row_by_file.items.len) return null;
    const row_idx_opt = graph.row_by_file.items[fidx];
    if (row_idx_opt == null) return null;
    const sites = graph.rows.items[@as(usize, row_idx_opt.?)].sites.items;
    if (sites.len == 0) return null;
    const req_kind = ImportSiteKind{ Require: call };
    const meta_kind = ImportSiteKind{ ImportMetaRequire: call };
    if (graph.has_site_kind(sites, req_kind) || graph.has_site_kind(sites, meta_kind)) { return .AsToday; }
    return null;
}
pub fn import_equals_site(graph: auto, file: FileId, declaration: ImportEqualsId): Site? {
    if (s := graph.find_stored_site(file, SiteKey{ ImportEquals: declaration })) { return finish_site(graph, s); }
    if (graph.find_site_answer(file, ImportSiteKind{ ImportEquals: declaration }) != null) { return .AsToday; }
    return null;
}
pub fn site_at(graph: auto, file: FileId, site_kind: ImportSiteKind): Site? {
    return switch (site_kind) {
        .Require call => site(graph, file, call),
        .ImportMetaRequire call => site(graph, file, call),
        .ImportEquals declaration => import_equals_site(graph, file, declaration),
        else => null,
    };
}
fn finish_site(graph: auto, s: StoredSite): Site {
    const shows_mark = shape(graph, s.target) == .EsModule
        && graph.plan.has(graph.plan.is_namespace_seen.items, s.target);
    const is_child_of_referrer = switch (s.target) {
        .Inner => false,
        else => switch (s.referrer) {
            .Inner inner => keeps_module_object(graph, ModuleRef{ File: inner.file }),
            else => keeps_module_object(graph, s.referrer),
        },
    };
    const is_file_target = switch (s.target) {
        .File => true,
        else => false,
    };
    const tracks_first = switch (s.target) {
        .File f => tracks_first_load(graph, f),
        else => false,
    };
    const records = shows_mark
        || is_child_of_referrer
        || keeps_module_object(graph, s.target)
        || (graph.plan.is_every_require_seen && is_file_target)
        || tracks_first;
    return Site{ Evaluate: EvaluateSite{ target: s.target, is_bare: s.is_bare, records: records } };
}
pub fn is_site_read_as_value(graph: auto, file: FileId, call: ExprId): bool {
    const unread_opt = graph.find_unread_site(file, call);
    if (unread_opt == null) return true;
    if (unread_opt.?) return false;
    const s_opt = graph.find_stored_site(file, SiteKey{ Call: call });
    if (s_opt == null) return true;
    if (!stands_without_object(graph, s_opt.?.target)) return true;
    const holders = graph.holders(file);
    for (h of holders) { if (h.call == call && h.is_needed_as_value) return true; }
    return false;
}
fn stands_without_object(graph: auto, module: ModuleRef): bool {
    return switch (shape(graph, module)) {
        .EsModule, .Names => true,
        .Value, .AsToday => false,
    };
}
pub fn holder(graph: auto, file: FileId, symbol: SymbolId): View? {
    const holders = graph.holders(file);
    let lo: usize = 0;
    let hi: usize = holders.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (holders[mid].symbol == symbol) {
            if (!holders[mid].is_needed_as_value) return holders[mid].view;
            return null;
        }
        if (holders[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
/// The holder in `const { name } = holder`, where each name is read from the module.
pub fn module_of_destructured_holder(graph: auto, file: FileId, expr: ExprId): ModuleRef? {
    const found_opt = graph.find_destructured_holder(file, expr);
    if (found_opt == null) return null;
    const found = found_opt.?;
    if (holder(graph, file, found.symbol) != null) return found.module;
    return null;
}
/// Sorted. `names.name` with `const names = await import("./module")`, where the name is a variable of the module.
pub fn members_of_import_calls(graph: auto, file: FileId): []const ExprId { return graph.row(file).members_of_import_calls.items; }
/// A file that an `import()` of `file` loads, and the file that declares a variable which is read off the result.
pub fn owners_behind_import_calls(graph: auto, file: FileId): []const FilePair {
    if (r := graph.find_row(file)) { return r.owners_behind_import_calls.items; }
    return EMPTY_FILE_PAIRS[0..0];
}
/// The module of `const { name } = await import("./module")`, where each name is a variable of the module.
pub fn module_of_pattern(graph: auto, file: FileId, pattern: PatId): ModuleRef? { return graph.find_pattern_of_import_call(file, pattern); }
pub fn destructured_holders(allocator: std.mem.Allocator, graph: auto, file: FileId): std.array_list.Managed(DestructuredHolderItem)! {
    let out = std.array_list.Managed(DestructuredHolderItem).init(allocator);
    errdefer out.deinit();
    for (entry of graph.row(file).destructured_holders.items) {
        if (holder(graph, file, entry.symbol) != null) { out.append(DestructuredHolderItem{ holder: entry.holder, module: entry.module })?; }
    }
    return out;
}
pub fn call_of_holder(graph: auto, file: FileId, symbol: SymbolId): ExprId? {
    const holders = graph.holders(file);
    let lo: usize = 0;
    let hi: usize = holders.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (holders[mid].symbol == symbol) {
            if (!holders[mid].is_needed_as_value) return holders[mid].call;
            return null;
        }
        if (holders[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn holder_of_unmarked_copy(graph: auto, file: FileId, symbol: SymbolId): HolderPair? {
    const holders = graph.holders(file);
    let lo: usize = 0;
    let hi: usize = holders.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (holders[mid].symbol == symbol) {
            const h = holders[mid];
            if (copy := h.copy) { if (h.is_needed_as_value && copy.runs_once && !copy.has_marker) { return HolderPair{ call: h.call, copy: copy }; } }
            return null;
        }
        if (holders[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn holder_of_answer(graph: auto, file: FileId, symbol: SymbolId): HolderPair? {
    const pair_opt = holder_of_unmarked_copy(graph, file, symbol);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    if (pair.copy.may_hold_answer && !pair.copy.is_looked_at && !pair.copy.is_called_through) { return pair; }
    return null;
}
pub fn holder_of_copy(graph: auto, file: FileId, symbol: SymbolId): HolderPair? {
    const pair_opt = holder_of_unmarked_copy(graph, file, symbol);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    const reads_answer = pair.copy.is_of_ordinary_object
        && holder_of_answer(graph, file, symbol) == null
        && names_read_on_answer(graph, file, symbol).len > 0;
    if (reads_answer) return pair;
    return null;
}
pub fn names_read_on_answer(graph: auto, file: FileId, sym: SymbolId): []const bindings_mod.SymbolAtomPair {
    const names = graph.row(file).names_read_on_answers.items;
    let start: usize = 0;
    let hi: usize = names.len;
    while (start < hi) {
        const mid = start + (hi - start) / 2;
        if (names[mid].symbol < sym) { start = mid + 1; } else { hi = mid; }
    }
    let end: usize = start;
    while (end < names.len && names[end].symbol == sym) : (end += 1) {}
    return names[start..end];
}
pub fn answer_member(graph: auto, file: FileId, access: ExprId): AnswerMember? {
    const member_opt = graph.find_answer_member(file, access);
    if (member_opt == null) return null;
    const m = member_opt.?;
    const is_read = holder_of_answer(graph, file, m.holder) != null
        || (m.name != null && holder_of_copy(graph, file, m.holder) != null);
    if (is_read) return m;
    return null;
}
pub fn member(graph: auto, file: FileId, access: ExprId): Member? {
    if (fixed := graph.find_fixed_member(file, access)) {
        switch (fixed.member) {
            .Binding => { if (!runs_body_once(graph, fixed.module)) return null; }
            else => {}
        }
        return finish_fixed_member(graph, fixed.module, fixed.member);
    }
    const binding_opt = graph.find_member_binding(file, access);
    if (binding_opt == null) {
        const own = graph.commonjs().own_member(file, access);
        if (stores_what_variable_holds(graph, file, access, own)) { return .Undefined; }
        return own;
    }
    const accessed_opt = graph.find_accessed(file, access);
    if (accessed_opt == null) return null;
    const accessed = accessed_opt.?;
    return finish_member(graph, accessed.module, binding_opt.?, accessed.request_kind);
}
pub fn member_behind_getters(allocator: std.mem.Allocator, graph: auto, file: FileId, access: ExprId): MemberBehindGetters?! {
    const accessed_opt = graph.find_accessed(file, access);
    if (accessed_opt == null) return null;
    const accessed = accessed_opt.?;
    let module = accessed.module;
    let name = accessed.name;
    if (accessed.request_kind == .Import
        || shape(graph, module) != .Value
        || !runs_body_once(graph, ModuleRef{ File: file }))
    { return null; }
    let holders = std.array_list.Managed(Sym).init(allocator);
    errdefer holders.deinit();
    let found_member: Member? = null;
    const limit = graph.commonjs().module_count();
    let step: usize = 0;
    while (step <= limit) : (step += 1) {
        const written_in = switch (module) {
            .Inner inner => inner.file,
            else => break,
        };
        if (written_in.raw != file.raw || !runs_body_once(graph, module)) break;
        const getter_opt = graph.commonjs().read_getter(module, name);
        if (getter_opt == null) break;
        const getter = getter_opt.?;
        let source: ModuleRef = undefined;
        let name_there: Atom = 0;
        let id: SymbolId = 0;
        switch (getter.target) {
            .Binding sym => {
                found_member = Member{ Binding: sym };
                break;
            }
            .Member mt => {
                source = mt.module;
                name_there = mt.name;
                id = mt.holder;
            }
        }
        holders.append(Sym{ file: file, id: id })?;
        const ret_opt = member(graph, file, getter.returned);
        if (ret_opt == null) break;
        switch (ret_opt.?) {
            .OnObject => {
                module = source;
                name = name_there;
            }
            .Copy => break,
            else => {
                found_member = ret_opt.?;
                break;
            }
        }
    }
    if (m := found_member) {
        return MemberBehindGetters{ holders: move holders, member: m };
    } else {
        holders.deinit();
        return null;
    }
}
/// `limit` of `__export(lib, { limit: () => limit }); lib.limit`: the variables of the file that members name.
pub fn bindings_read_as_members(allocator: std.mem.Allocator, graph: auto, file: FileId): std.array_list.Managed(SymbolId)! {
    let out = std.array_list.Managed(SymbolId).init(allocator);
    errdefer out.deinit();
    const r = graph.row(file);
    for (entry of r.fixed_members.items) {
        switch (entry.member) {
            .Binding sym => { if (sym.file.raw == file.raw) out.append(sym.id)?; }
            else => {}
        }
    }
    for (sp of r.namespaces_spread.items) { for (pair of sp.names.items) { out.append(pair.symbol)?; } }
    return out;
}
/// The `{ ...lib }` of `__export(lib, { limit: () => limit })`: the names and the variables behind their getters.
pub fn names_of_namespace_spread(graph: auto, file: FileId, spread: ExprId): ([]const bindings_mod.AtomSymbolPair)? {
    const spreads = graph.row(file).namespaces_spread.items;
    let lo: usize = 0;
    let hi: usize = spreads.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (spreads[mid].expr == spread) {
            if (runs_body_once(graph, ModuleRef{ File: file })) return spreads[mid].names.items;
            return null;
        }
        if (spreads[mid].expr < spread) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn stores_what_variable_holds(graph: auto, file: FileId, access: ExprId, m_opt: Member?): bool {
    if (m_opt == null) return false;
    const export_id = switch (m_opt.?) {
        .Variable e => e,
        else => return false,
    };
    if (mod := graph.commonjs().module_of_store_of_nothing(file, access)) {
        return graph.synthetic_export(export_id).module.eql(mod) && runs_body_once(graph, mod);
    }
    return false;
}
pub fn runs_body_once(graph: auto, module: ModuleRef): bool {
    const begins_once = switch (module) {
        .File file => caches_evaluation_error(graph, module) && !may_be_reevaluated(graph, file),
        .Inner => true,
        else => false,
    };
    return begins_once && !may_be_evicted(graph, module) && !may_be_mocked(graph, module);
}
pub fn member_named(graph: auto, module: ModuleRef, name: Atom): Member? {
    const key = ModuleAtomKey{ module: module, name: name };
    if (found := graph.plan.named_members.get(key)) {
        return switch (found) {
            .Fixed m => finish_fixed_member(graph, module, m),
            .Binding b => finish_member(graph, module, b, .Require),
        };
    }
    if (variable := variable_of(graph, module, name)) { return graph.commonjs().required_member(module, variable); }
    return null;
}
pub fn binding_of_member_named(graph: auto, module: ModuleRef, name: Atom): ImportBinding? {
    const key = ModuleAtomKey{ module: module, name: name };
    if (found := graph.plan.named_members.get(key)) {
        return switch (found) {
            .Binding b => b,
            .Fixed => null,
        };
    }
    return null;
}
fn is_object_seen(graph: auto, module: ModuleRef): bool {
    return switch (shape(graph, module)) {
        .EsModule => graph.plan.has(graph.plan.is_namespace_seen.items, module),
        .Names => false,
        .Value, .AsToday => true,
    };
}
fn finish_fixed_member(graph: auto, module: ModuleRef, m: Member): Member {
    return switch (m) {
        .Marker => {
            if (is_object_seen(graph, module)) return .OnObject;
            if (mk := marker(graph, module)) return Member{ Marker: mk };
            return .OnObject;
        }
        else => m,
    };
}
fn finish_member(graph: auto, accessed: ModuleRef, binding: ImportBinding, request_kind: ModuleRequestKind): Member? {
    const is_es_module = switch (shape(graph, accessed)) {
        .EsModule => true,
        .Names, .Value => false,
        .AsToday => return null,
    };
    return switch (binding) {
        .Variable sym => if (is_es_module || stands_without_object(graph, accessed))
            Member{ Binding: sym }
        else
            .OnObject,
        .Synthetic variable => {
            if (is_es_module) return null;
            return switch (request_kind) {
                .Import => graph.commonjs().imported_member(variable),
                .Require => graph.commonjs().required_member(accessed, variable),
            };
        }
        else => null,
    };
}
pub fn variable_of(graph: auto, module: ModuleRef, name: Atom): SyntheticExportId? {
    return graph.plan.variables.get(ModuleAtomKey{ module: module, name: name });
}
pub fn erased(graph: auto, file: FileId, statement: StmtId): bool {
    return binarySearchFileStmt(graph.plan.erased_statements.items, file, statement) != null
        || graph.commonjs().erased(file, statement)
        || graph.is_placeholder(file);
}
pub fn half(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.order.is_half.items, module); }
pub fn may_run_before(graph: auto, importer: ModuleRef, exporter: ModuleRef): bool {
    return half(graph, importer) || may_run_before_on_one_ring(graph, importer, exporter);
}
pub fn may_run_before_on_one_ring(graph: auto, importer: ModuleRef, exporter: ModuleRef): bool {
    const imp_num = graph.plan.order.numbers.number_of(importer);
    const exp_num = graph.plan.order.numbers.number_of(exporter);
    const imp_comp: u32? = if (n := imp_num) graph.plan.order.component_of.items[n] else null;
    const exp_comp: u32? = if (n := exp_num) graph.plan.order.component_of.items[n] else null;
    return imp_comp == exp_comp
        || graph.plan.has(graph.plan.order.is_required_at_any_time.items, importer);
}
pub fn is_loaded_by_loader(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .File => graph.plan.has(graph.plan.order.is_loaded_by_loader.items, module),
        else => false,
    };
}
pub fn is_required_during_load(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .File => graph.plan.has(graph.plan.order.is_required_during_load.items, module),
        else => false,
    };
}
pub fn may_fail_in_require(graph: auto, file: FileId): bool {
    return graph.plan.has(graph.plan.order.may_fail_in_require.items, ModuleRef{ File: file });
}
pub fn is_importable_during_evaluation(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .File => graph.plan.has(graph.plan.order.is_importable_during_evaluation.items, module),
        else => false,
    };
}
pub fn is_imported_as_es_module(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .File => graph.plan.has(graph.plan.order.is_imported_as_es_module.items, module),
        else => false,
    };
}
pub fn is_imported_as_namespace(graph: auto, module: ModuleRef): bool {
    return graph.plan.has(graph.plan.is_imported_as_namespace.items, module)
        || is_marked(graph.plan.externals_imported_as_namespace.items, module);
}
pub fn runs_tests(graph: auto): bool { return graph.plan.runs_tests; }
pub fn lists_files_in_cache(graph: auto): bool { return graph.plan.runs_tests; }
pub fn may_be_evicted(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .Inner => false,
        else => graph.plan.may_evict_every_module
            || is_marked(graph.plan.test_run.may_be_evicted.items, module),
    };
}
pub fn is_test_file(graph: auto, file: FileId): bool { return is_marked(graph.plan.test_run.is_test_file.items, ModuleRef{ File: file }); }
pub fn is_reloadable(graph: auto, file: FileId): bool { return is_marked(graph.plan.test_run.is_reloadable.items, ModuleRef{ File: file }); }
pub fn is_named_by_copies(graph: auto, module: ModuleRef): bool { return graph.plan.named_by_copies.contains(module); }
pub fn reaches_entries_of_cache(graph: auto): bool {
    const reaches = graph.plan.reaches_entries_of_cache ?? true;
    return graph.plan.may_evict_every_module || (lists_files_in_cache(graph) && reaches);
}
pub fn may_entry_in_cache_stand_under(graph: auto, name: []const u8, find_cache_fn: auto): bool {
    const stored = graph.plan.library_modules_stored_in_cache.items;
    if (stored.len == 0) return false;
    if (rt := find_cache_fn(name)) { return containsRuntimeModule(stored, rt); }
    return false;
}
pub fn tracks_first_load(graph: auto, file: FileId): bool {
    return (graph.plan.library_modules_stored_in_cache.items.len > 0 || graph.plan.asks_loader_functions)
        && graph.kind(file) == .CommonJs
        && is_code_of_program(graph, ModuleRef{ File: file });
}
pub fn rejects_require_cache_override(graph: auto, module: RuntimeModule): bool {
    return module != .Bun && !containsRuntimeModule(graph.plan.library_modules_stored_in_cache.items, module);
}
pub fn is_imported_by_alias(graph: auto, module: ModuleRef, spelling: Spelling): bool {
    const set = switch (spelling) {
        .WithoutExtension => graph.plan.is_imported_without_extension.items,
        .WithOtherExtension => graph.plan.is_imported_with_other_extension.items,
        .AsDirectory => graph.plan.is_imported_as_directory.items,
    };
    return graph.plan.has(set, module);
}
pub fn may_be_reevaluated(graph: auto, file: FileId): bool {
    const k = graph.kind(file);
    return (k == .SourceText || k == .CommonJs)
        && graph.plan.has(graph.plan.may_be_reevaluated.items, ModuleRef{ File: file });
}
pub fn has_template_objects_of_each_run(graph: auto, file: FileId): bool { return graph.kind(file) == .CommonJs && may_be_reevaluated(graph, file); }
pub fn is_instantiated_ahead(graph: auto, file: FileId): bool { return graph.has_instances(file) || is_in_rerun_component(graph, file); }
pub fn is_in_rerun_component(graph: auto, file: FileId): bool {
    const module = ModuleRef{ File: file };
    if (graph.kind(file) != .SourceText || !half(graph, module)) return false;
    if (number := graph.plan.order.numbers.number_of(module)) {
        const comp = graph.plan.order.component_of.items[number];
        return graph.plan.has_es_module_that_runs_again.items[@as(usize, comp)];
    }
    return false;
}
pub fn makes_scope_ahead(graph: auto, file: FileId): bool { return is_instantiated_ahead(graph, file) && may_be_reevaluated(graph, file); }
pub fn may_be_mocked(graph: auto, module: ModuleRef): bool {
    const is_bun_test = switch (module) {
        .Runtime rt => rt == .BunTest,
        else => false,
    };
    if (graph.plan.may_mock_every_module && !is_bun_test) return true;
    return switch (module) {
        .Runtime rt => containsRuntimeModule(graph.plan.mocked_runtime_modules.items, rt),
        else => graph.plan.has(graph.plan.may_be_mocked.items, module),
    };
}
pub fn is_named_by_mock(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .Runtime rt => containsRuntimeModule(graph.plan.runtime_modules_named_by_mocks.items, rt),
        .External => graph.plan.may_mock_every_module
            || is_marked(graph.plan.externals_named_by_mocks.items, module),
        else => graph.plan.may_mock_every_module
            || graph.plan.has(graph.plan.is_named_by_mock.items, module),
    };
}
/// The names that the mocks of the file have, if they are known.
pub fn names_of_mocks(graph: auto, file: FileId): ([]const Atom)? {
    if (graph.plan.may_mock_every_module) return null;
    if (names := graph.plan.names_of_mocks.get(file)) { return names.items; }
    return null;
}
/// Whether a spy may add the name to any mock.
pub fn is_installed_by_spy(graph: auto, name: Atom): bool { return graph.plan.spied_names.contains(name); }
pub fn is_any_module_named_by_mock(graph: auto): bool { return graph.plan.may_mock_every_module || graph.plan.is_any_module_named_by_mock; }
pub fn is_exposed_by_test_runner(graph: auto, module: RuntimeModule): bool {
    return graph.plan.exposes_all_runtime_modules
        || containsRuntimeModule(graph.plan.exposed_runtime_modules.items, module);
}
pub fn is_named_to_test_runner(graph: auto, module: RuntimeModule): bool {
    return containsRuntimeModule(graph.plan.exposed_runtime_modules.items, module);
}
pub fn runtime_modules_named_by_mocks(graph: auto): []const RuntimeModule { return graph.plan.runtime_modules_named_by_mocks.items; }
pub fn is_name_without_code_that_mocks_give(graph: auto, name: Atom): bool {
    return containsAtom(graph.plan.names_without_code_that_mocks_give.items, name);
}
/// Whether no file or package provides the requested module, and mocks name it.
pub fn is_absent_module(graph: auto, module: ModuleRef): bool { return is_marked(graph.plan.absent_modules.items, module); }
pub fn is_found_by_loader_for_test_file(graph: auto, module: ModuleRef, importer: FileId): bool {
    const matches_imp = switch (module) {
        .External ext => ext.importer.raw == importer.raw,
        else => false,
    };
    if (!matches_imp) return false;
    if (binarySearchFileId(graph.plan.test_files_that_ask_loader.items, importer) == null) return false;
    return graph.external_kind(module) != .HostValue;
}
pub fn is_made_by_mocks_alone(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .External ext => ext.type_attribute == null
            && containsAtom(graph.plan.names_without_code_that_mocks_give.items, ext.specifier),
        else => false,
    };
}
pub fn is_require_made_by_file_imported(graph: auto, file: FileId): bool {
    return binarySearchFileId(graph.plan.makers_of_imported_requires.items, file) != null;
}
pub fn holds_replaceable_variable(graph: auto, file: FileId): bool {
    const replaced = graph.plan.replaced_variables.items;
    let lo: usize = 0;
    let hi: usize = replaced.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (replaced[mid].file.raw < file.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return lo < replaced.len && replaced[lo].file.raw == file.raw;
}
pub fn is_replaceable(graph: auto, variable: Sym): bool {
    const replaced = graph.plan.replaced_variables.items;
    return replaced.len > 0 && binarySearchSym(replaced, variable) != null;
}
pub fn caches_evaluation_error(graph: auto, module: ModuleRef): bool {
    return switch (module) {
        .File => is_code_of_program(graph, module),
        .Facade, .Check => true,
        .Inner inner => {
            if (found := graph.wrapped().of_callback(inner.file, inner.callback)) {
                return found.caches_evaluation_error || is_never_required_behind_throw(graph, module);
            }
            return false;
        }
        .Runtime, .External => false,
    };
}
/// Every call that evaluates the wrapped module stands in the top-level code of a body, where nothing catches what the module throws.
fn is_never_required_behind_throw(graph: auto, module: ModuleRef): bool {
    const file = switch (module) {
        .Inner inner => inner.file,
        else => return false,
    };
    return !runs_tests(graph)
        && !may_be_reevaluated(graph, file)
        && !graph.plan.has(graph.plan.order.is_required_at_any_time.items, module);
}
pub fn find_commonjs_main(graph: auto, entry_points: []const EntryPoint): FileId? {
    if (entry_points.len == 1) {
        const fid = FileId{ raw: entry_points[0].file };
        if (graph.kind(fid) == .CommonJs) return fid;
    }
    return null;
}
pub fn keeps_module_object(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.keeps_module_object.items, module); }
pub fn reaches_module_objects(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.reaches_module_objects.items, module); }
pub fn exposes_global_object(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.exposes_global_object.items, module); }
pub fn originals_beside_mocks_may_run(graph: auto): bool { return graph.plan.runs_as_original != null; }
/// Whether the compiled code of a CommonJS file may run a second time, as the original of its mock.
pub fn may_run_as_original(graph: auto, file: FileId): bool {
    if (graph.plan.runs_as_original == null) return false;
    const runs = graph.plan.runs_as_original.?.items;
    const fidx = @as(usize, file.raw);
    if (fidx >= runs.len || !runs[fidx]) return false;
    if (graph.kind(file) != .CommonJs) return false;
    const sh = shape(graph, ModuleRef{ File: file });
    return sh == .Value || sh == .AsToday;
}
pub fn is_found_by_name(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.is_found_by_name.items, module); }
pub fn settled(graph: auto, module: ModuleRef, name: Atom): bool { return graph.commonjs().settled(module, name); }
pub fn ignores_this(graph: auto, module: ModuleRef, name: Atom): bool { return graph.commonjs().ignores_this(module, name); }
pub fn is_marker_stored(graph: auto, module: ModuleRef): bool { return graph.plan.has(graph.plan.is_marker_stored.items, module); }
pub fn marker(graph: auto, module: ModuleRef): KnownMarker? {
    return switch (shape(graph, module)) {
        .EsModule => if (!is_marker_stored(graph, module)) .Present else null,
        .Names, .Value => graph.commonjs().marker(module),
        .AsToday => null,
    };
}
pub fn marker_for_imports(graph: auto, module: ModuleRef): KnownMarker? {
    return switch (shape(graph, module)) {
        .Names, .Value => graph.commonjs().marker_for_imports(module),
        .EsModule, .AsToday => marker(graph, module),
    };
}
pub fn facade(graph: auto, module: ModuleRef): ModuleRef? { return graph.commonjs().facade(module); }
pub fn exports_of(graph: auto, module: ModuleRef): []const ModuleExport {
    return switch (module) {
        .File file => if (graph.has_record(file)) graph.exports(file) else EMPTY_MODULE_EXPORTS[0..0],
        .Facade file => graph.commonjs().facade_exports(file),
        else => EMPTY_MODULE_EXPORTS[0..0],
    };
}
pub fn inner_modules(graph: auto, file: FileId): []const FnId {
    if (graph.plan.inner_callbacks.items.len == 0) return EMPTY_FN_IDS[0..0];
    return graph.plan.inner_callbacks_of(file);
}
pub fn inner_module(graph: auto, file: FileId, callback: FnId): ModuleRef? {
    const module = ModuleRef{ Inner: InnerModuleRef{ file: file, callback: callback } };
    if (graph.plan.order.numbers.number_of(module) != null) return module;
    return null;
}
pub fn in_order_of_stars(
    allocator: std.mem.Allocator,
    graph: auto,
    module: ModuleRef,
    requests: []const PlanModuleRequest,
    reorder_fn: auto,
): std.array_list.Managed(PlanModuleRequest)! {
    let out = std.array_list.Managed(PlanModuleRequest).init(allocator);
    errdefer out.deinit();
    switch (module) {
        .File file => {
            if (binarySearchFileId(graph.plan.files_with_late_stars.items, file) != null) {
                reorder_fn(&out, requests)?;
                return out;
            }
        }
        else => {}
    }
    out.appendSlice(requests)?;
    return out;
}
pub fn requests_of(graph: auto, module: ModuleRef): []const PlanModuleRequest {
    if (range := graph.plan.final_ranges.get(module)) { return graph.plan.final_requests.items[@as(usize, range.start)..@as(usize, range.end)]; }
    return switch (module) {
        .File file => if (graph.has_record(file)) graph.requests(file) else EMPTY_REQUESTS[0..0],
        .Inner inner => {
            if (pos := binarySearchInner(graph.plan.inner_modules(), inner.file, inner.callback)) {
                return graph.plan.inner_requests.items[pos].items;
            }
            return EMPTY_REQUESTS[0..0];
        }
        else => EMPTY_REQUESTS[0..0],
    };
}
pub fn look_at(graph: auto, module: ModuleRef) {
    graph.plan.reopen();
    graph.commonjs_exports.look_at(module);
}
pub fn name_sources(graph: auto, module: ModuleRef): []const ModuleRef { return graph.commonjs().name_sources(module); }
pub fn object_sources(graph: auto, module: ModuleRef): []const ModuleRef { return graph.commonjs().object_sources(module); }
pub fn set_keeps_module_object(graph: auto, module: ModuleRef) {
    if (number := graph.plan.order.numbers.number_of(module)) { graph.plan.keeps_module_object.items[number] = true; }
    look_at(graph, module);
}
pub fn set_reaches_module_objects(graph: auto, module: ModuleRef) {
    if (number := graph.plan.order.numbers.number_of(module)) { graph.plan.reaches_module_objects.items[number] = true; }
}
pub fn set_exposes_global_object(graph: auto, module: ModuleRef) {
    if (number := graph.plan.order.numbers.number_of(module)) { graph.plan.exposes_global_object.items[number] = true; }
}
pub fn asks_loader_functions(graph: auto): bool { return graph.plan.asks_loader_functions; }
pub fn lists_names_of_statements(graph: auto): bool { return graph.plan.lists_names_of_statements; }
pub fn set_lists_names_of_statements(graph: auto) { graph.plan.lists_names_of_statements = true; }
pub fn set_asks_loader_functions(graph: auto) { graph.plan.asks_loader_functions = true; }
/// The program loads only compiled code: at run time the loader refuses every file that is not in the image.
pub fn is_closed_world(graph: auto): bool { return graph.plan.is_closed_world; }
pub fn set_closed_world(graph: auto) { graph.plan.is_closed_world = true; }
pub fn computed_names_ask_loader_functions(graph: auto): bool { return graph.plan.computed_names_ask_loader_functions; }
/// The functions, sorted, that get the object of their module where they are called off it. No others do.
pub fn set_functions_given_namespaces(graph: auto, move functions: std.array_list.Managed(Sym)) {
    if (graph.plan.functions_given_namespaces != null) { graph.plan.functions_given_namespaces.?.deinit(); }
    graph.plan.functions_given_namespaces = move functions;
}
pub fn is_given_namespace(graph: auto, function: Sym): bool {
    if (graph.plan.functions_given_namespaces == null) return true;
    return binarySearchSym(graph.plan.functions_given_namespaces.?.items, function) != null;
}
pub fn set_computed_names_ask_loader_functions(graph: auto) { graph.plan.computed_names_ask_loader_functions = true; }
pub fn set_answers_for_names_itself(graph: auto) { graph.plan.answers_for_names_itself = true; }
pub fn find_why_name_is_path_alone(graph: auto, files: auto, file: FileId, name: ExprId, find_fn: auto): PathAlone? {
    if (graph.plan.answers_for_names_itself) return null;
    return find_fn(files.analysis(file), &files.atoms, name);
}
pub fn knows_texts_that_spell_files(graph: auto): bool { return graph.plan.order.texts_that_spell_files != null; }
pub fn texts_that_spell_files_in(graph: auto, file: FileId): []const TextThatSpellsFile {
    if (graph.plan.order.texts_that_spell_files == null) return EMPTY_TEXTS[0..0];
    const texts = graph.plan.order.texts_that_spell_files.?.items;
    let start: usize = 0;
    let hi: usize = texts.len;
    while (start < hi) {
        const mid = start + (hi - start) / 2;
        if (texts[mid].written_in.raw < file.raw) { start = mid + 1; } else { hi = mid; }
    }
    let end: usize = start;
    while (end < texts.len && texts[end].written_in.raw == file.raw) : (end += 1) {}
    return texts[start..end];
}
pub fn set_is_found_by_name(graph: auto, module: ModuleRef) {
    if (number := graph.plan.order.numbers.number_of(module)) { graph.plan.is_found_by_name.items[number] = true; }
}
pub fn set_namespace_is_seen(graph: auto, module: ModuleRef) {
    if (number := graph.plan.order.numbers.number_of(module)) { graph.plan.is_namespace_seen.items[number] = true; }
}
pub fn finish_plan(allocator: std.mem.Allocator, graph: auto)! {
    if (graph.plan.stage == .Finished) return;
    settle_holders(allocator, graph)?;
    let linked_files = find_linked_files(allocator, graph, .CommonJs)?;
    defer linked_files.~init();
    let data_files = find_linked_files(allocator, graph, .Data)?;
    defer data_files.~init();
    let prefixes = collect_prefixes(allocator, graph, &linked_files)?;
    defer {
        for (*p of prefixes.items) { p.~init(); }
        prefixes.deinit();
    }
    let old_it = graph.plan.final_checks.valueIterator();
    while (v := old_it.next()) { v.deinit(); }
    graph.plan.final_checks.deinit();
    graph.plan.final_checks = settle_checks(allocator, graph, &linked_files, prefixes.items)?;
    let settled_reqs = settle_requests(allocator, graph, prefixes.items, &data_files)?;
    graph.plan.final_requests.deinit();
    graph.plan.final_ranges.deinit();
    graph.plan.final_requests = move settled_reqs.requests;
    graph.plan.final_ranges = move settled_reqs.ranges;
    graph.plan.is_every_require_seen = containsBool(graph.plan.reaches_module_objects.items, true)
        || containsBool(graph.plan.exposes_global_object.items, true)
        || graph.plan.may_mock_every_module
        || containsBool(graph.plan.may_be_mocked.items, true);
    graph.plan.stage = .Finished;
}
pub fn settle_holders(allocator: std.mem.Allocator, graph: auto)! {
    let needs_object = std.array_list.Managed(bool).init(allocator);
    defer needs_object.deinit();
    for (r of graph.rows.items) { for (h of r.holders.items) { needs_object.append(!stands_without_object(graph, h.view.moduleOf()))?; } }
    let idx: usize = 0;
    for (*r of graph.rows.items) {
        for (*h of r.holders.items) {
            h.is_needed_as_value = h.is_needed_as_value || needs_object.items[idx];
            idx += 1;
        }
    }
    graph.plan.stage = graph.plan.stage.maxWith(.HoldersSettled);
}
fn settle_checks(
    allocator: std.mem.Allocator,
    graph: auto,
    linked: *const LinkedFiles,
    prefixes: []const PrefixOutput,
): std.AutoHashMap(FileId, std.array_list.Managed(CheckPair))! {
    let result = std.AutoHashMap(FileId, std.array_list.Managed(CheckPair)).init(allocator);
    errdefer {
        let it = result.valueIterator();
        while (v := it.next()) { v.deinit(); }
        result.deinit();
    }
    let is_linked = std.array_list.Managed(bool).init(allocator);
    defer is_linked.deinit();
    let importers = std.array_list.Managed(FileId).init(allocator);
    defer importers.deinit();
    for (entry of prefixes) {
        const root = entry.root;
        const written = graph.commonjs().checked_copies(root);
        if (written.len == 0) continue;
        is_linked.clearRetainingCapacity();
        is_linked.appendNTimes(false, linked.by_importer.items.len)?;
        is_linked.items[@as(usize, root.raw)] = true;
        importers.clearRetainingCapacity();
        importers.append(root)?;
        while (importers.items.len > 0) {
            const file = importers.pop().?;
            for (target of linked.by_importer.items[@as(usize, file.raw)].items) {
                const tidx = @as(usize, target.raw);
                if (!is_linked.items[tidx]) {
                    is_linked.items[tidx] = true;
                    importers.append(target)?;
                }
            }
        }
        let left = std.array_list.Managed(CheckPair).init(allocator);
        errdefer left.deinit();
        for (pair of written) {
            const imp_idx = @as(usize, graph.failure(pair.failure).importer.raw);
            if (is_linked.items[imp_idx]) { left.append(pair)?; }
        }
        if (!is_loaded_by_loader(graph, ModuleRef{ File: root })) {
            let stored = find_copies_stored_by(allocator, graph, entry.facades.items)?;
            defer stored.deinit();
            let write: usize = 0;
            for (pair of left.items) {
                if (stored.contains(pair.export_id.raw)) {
                    left.items[write] = pair;
                    write += 1;
                }
            }
            left.shrinkRetainingCapacity(write);
        }
        if (left.items.len > 0) {
            result.put(root, move left)?;
        } else { left.deinit(); }
    }
    return result;
}
fn find_copies_stored_by(allocator: std.mem.Allocator, graph: auto, modules: []const ModuleRef): std.AutoHashMap(u32, void)! {
    let stored = std.AutoHashMap(u32, void).init(allocator);
    errdefer stored.deinit();
    for (module of modules) {
        switch (module) {
            .Facade fac => { for (c of graph.commonjs().copies(fac)) { stored.put(c.raw, {})?; } }
            else => {}
        }
    }
    return stored;
}
pub fn checks_of(graph: auto, root: FileId): []const CheckPair {
    if (found := graph.plan.final_checks.get(root)) { return found.items; }
    return EMPTY_CHECKS[0..0];
}
pub fn check_every_written_importer(allocator: std.mem.Allocator, graph: auto)! {
    for (root of graph.plan.order.prefix_roots.items) {
        const written = graph.commonjs().checked_copies(root);
        if (written.len > 0) {
            let copy = std.array_list.Managed(CheckPair).init(allocator);
            errdefer copy.deinit();
            copy.appendSlice(written)?;
            if (prev := graph.plan.final_checks.fetchPut(root, move copy)?) {
                let old_val = prev.value;
                old_val.deinit();
            }
        }
    }
}
pub fn find_check_of_copy_that_nothing_stores(allocator: std.mem.Allocator, graph: auto): MissingCheckResult?! {
    let roots = std.array_list.Managed(FileId).init(allocator);
    defer roots.deinit();
    let key_it = graph.plan.final_checks.keyIterator();
    while (k := key_it.next()) { if (!is_loaded_by_loader(graph, ModuleRef{ File: k.* })) { roots.append(k.*)?; } }
    std.mem.sort(FileId, roots.items, empty_ctx, lessThanFileId);
    let front_targets = std.array_list.Managed(ModuleRef).init(allocator);
    defer front_targets.deinit();
    for (root of roots.items) {
        front_targets.clearRetainingCapacity();
        const check_ref = ModuleRef{ Check: root };
        for (req of requests_of(graph, ModuleRef{ File: root })) {
            if (req.target.eql(check_ref)) break;
            front_targets.append(req.target)?;
        }
        let stored = find_copies_stored_by(allocator, graph, front_targets.items)?;
        defer stored.deinit();
        for (chk of checks_of(graph, root)) {
            if (stored.contains(chk.export_id.raw)) continue;
            const written = graph.failure(chk.failure);
            const imp_ref = ModuleRef{ File: written.importer };
            const owner_ref = graph.synthetic_export(chk.export_id).module;
            let any_left_out = graph.is_left_out(imp_ref) || graph.is_left_out(owner_ref);
            if (!any_left_out) { if (exp_ref := written.exporter()) { if (graph.is_left_out(exp_ref)) any_left_out = true; } }
            if (!any_left_out) { return MissingCheckResult{ root: root, module: owner_ref }; }
        }
    }
    return null;
}
fn find_linked_file(graph: auto, req: PlanModuleRequest): FileId? {
    const target = switch (req.target) {
        .File f => f,
        else => return null,
    };
    const is_followed = req.kind() == .Import
        && (is_code_of_program(graph, req.target)
            || graph.plan.order.makes_values_at_load.items[@as(usize, target.raw)])
        && (!graph.is_left_out(req.target) || graph.is_placeholder(target));
    return if (is_followed) target else null;
}
fn find_linked_files(allocator: std.mem.Allocator, graph: auto, kind_of_targets: ModuleKind): LinkedFiles! {
    const file_count = graph.row_by_file.items.len;
    let successors = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    errdefer {
        for (*l of successors.items) { l.deinit(); }
        successors.deinit();
    }
    let i: usize = 0;
    while (i < file_count) : (i += 1) { successors.append(std.array_list.Managed(FileId).init(allocator))?; }
    let targets = std.array_list.Managed(FileId).init(allocator);
    defer targets.deinit();
    let imports = std.array_list.Managed(FilePair).init(allocator);
    defer imports.deinit();
    for (file of graph.record_files()) {
        if (!is_code_of_program(graph, ModuleRef{ File: file }) || graph.kind(file) != .SourceText) { continue; }
        for (req of graph.requests(file)) {
            if (target := find_linked_file(graph, req)) {
                const tk = graph.kind(target);
                if (tk == kind_of_targets) {
                    targets.append(target)?;
                } else if (tk != .SourceText) { continue; }
                successors.items[@as(usize, file.raw)].append(target)?;
                imports.append(FilePair{ first: target, second: file })?;
            }
        }
    }
    let is_target = std.array_list.Managed(bool).init(allocator);
    errdefer is_target.deinit();
    is_target.appendNTimes(false, file_count)?;
    for (t of targets.items) { is_target.items[@as(usize, t.raw)] = true; }
    let leads_to_target = find_files_that_lead_to(allocator, targets.items, imports.items, file_count)?;
    defer leads_to_target.deinit();
    for (*imported of successors.items) {
        let write: usize = 0;
        for (f of imported.items) {
            if (leads_to_target.items[@as(usize, f.raw)]) {
                imported.items[write] = f;
                write += 1;
            }
        }
        imported.shrinkRetainingCapacity(write);
    }
    let es_modules_by_importer = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    errdefer {
        for (*l of es_modules_by_importer.items) { l.deinit(); }
        es_modules_by_importer.deinit();
    }
    let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer {
        for (*l of edges.items) { l.deinit(); }
        edges.deinit();
    }
    for (imp_list of successors.items) {
        let es_list = std.array_list.Managed(FileId).init(allocator);
        errdefer es_list.deinit();
        let edge_list = std.array_list.Managed(u32).init(allocator);
        errdefer edge_list.deinit();
        for (f of imp_list.items) {
            if (!is_target.items[@as(usize, f.raw)]) {
                es_list.append(f)?;
                edge_list.append(f.raw)?;
            }
        }
        es_modules_by_importer.append(move es_list)?;
        edges.append(move edge_list)?;
    }
    let scc = strongly_connected_components(allocator, edges.items)?;
    defer scc.~init();
    let ways = find_ways(
        allocator,
        successors.items,
        es_modules_by_importer.items,
        is_target.items,
        scc.ring_of.items,
        scc.rings.items,
    )?;
    return LinkedFiles{
        allocator: allocator,
        es_modules_by_importer: move es_modules_by_importer,
        by_importer: move successors,
        is_target: move is_target,
        ways: move ways,
    };
}
fn find_entries_of_cycles(allocator: std.mem.Allocator, graph: auto, linked: *const LinkedFiles): std.array_list.Managed(FileId)! {
    const component_of = graph.plan.order.component_of.items;
    let sizes = std.array_list.Managed(u32).init(allocator);
    defer sizes.deinit();
    sizes.appendNTimes(0, component_of.len)?;
    for (comp of component_of) { sizes.items[@as(usize, comp)] += 1; }
    let is_entered = std.array_list.Managed(bool).init(allocator);
    defer is_entered.deinit();
    is_entered.appendNTimes(false, linked.by_importer.items.len)?;
    for (root of graph.plan.order.prefix_roots.items) { is_entered.items[@as(usize, root.raw)] = true; }
    let imp_idx: usize = 0;
    while (imp_idx < linked.by_importer.items.len) : (imp_idx += 1) {
        for (target of linked.by_importer.items[imp_idx].items) {
            const tidx = @as(usize, target.raw);
            if (component_of[imp_idx] != component_of[tidx]) { is_entered.items[tidx] = true; }
        }
    }
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    for (file of graph.record_files()) {
        const fidx = @as(usize, file.raw);
        if (is_entered.items[fidx]
            && sizes.items[@as(usize, component_of[fidx])] > 1
            && linked.by_importer.items[fidx].items.len > 0)
        { out.append(file)?; }
    }
    return out;
}
pub fn list_roots_left_to_loader(allocator: std.mem.Allocator, graph: auto): std.array_list.Managed(FileId)! {
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    for (root of graph.plan.order.prefix_roots.items) { if (is_loaded_by_loader(graph, ModuleRef{ File: root })) { out.append(root)?; } }
    return out;
}
pub fn prefix_roots(graph: auto): []const FileId { return graph.plan.order.prefix_roots.items; }
pub fn facade_dependencies(allocator: std.mem.Allocator, graph: auto, file: FileId): std.array_list.Managed(FileId)! {
    let owners = std.array_list.Managed(FileId).init(allocator);
    errdefer owners.deinit();
    for (copy of graph.commonjs().copies(file)) {
        switch (graph.synthetic_export(copy).module) {
            .File owner => {
                if (owner.raw != file.raw
                    && !containsFileId(owners.items, owner)
                    && facade(graph, ModuleRef{ File: owner }) != null)
                { owners.append(owner)?; }
            }
            else => {}
        }
    }
    return owners;
}
fn is_es_module_of_program(graph: auto, file: FileId): bool {
    return is_code_of_program(graph, ModuleRef{ File: file }) && graph.kind(file) == .SourceText;
}
fn is_prefix_root(graph: auto, file: FileId): bool { return binarySearchFileId(graph.plan.order.prefix_roots.items, file) != null; }
fn collect_prefixes(allocator: std.mem.Allocator, graph: auto, linked_files: *const LinkedFiles): std.array_list.Managed(PrefixOutput)! {
    let roots = std.array_list.Managed(FileId).init(allocator);
    defer roots.deinit();
    for (file of graph.record_files()) { if (is_es_module_of_program(graph, file) && is_prefix_root(graph, file)) { roots.append(file)?; } }
    return collect_prefixes_of(allocator, graph, roots.items, linked_files, true);
}
fn collect_prefixes_of(
    allocator: std.mem.Allocator,
    graph: auto,
    roots: []const FileId,
    linked: *const LinkedFiles,
    skip_loader_roots: bool,
): std.array_list.Managed(PrefixOutput)! {
    let prefixes = std.array_list.Managed(Prefix).init(allocator);
    defer {
        for (*p of prefixes.items) { p.~init(); }
        prefixes.deinit();
    }
    for (root of roots) {
        const is_read_by_require = binarySearchFileId(graph.plan.order.required_prefix_roots.items, root) != null;
        const without_prefix = skip_loader_roots && is_loaded_by_loader(graph, ModuleRef{ File: root });
        const chain = if (without_prefix)
            Chain.init(allocator)
        else
            linked.follow_chain(root, is_read_by_require)?;
        prefixes.append(Prefix{
            root: root,
            is_read_by_require: is_read_by_require,
            chain: move chain,
        })?;
    }
    let walks = std.array_list.Managed(WalkKey).init(allocator);
    defer walks.deinit();
    for (p of prefixes.items) { if (w := p.walk()) { walks.append(w)?; } }
    dedupWalkKeys(&walks);
    let found = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer {
        for (*l of found.items) { l.deinit(); }
        found.deinit();
    }
    let steps = LoadSteps.init(allocator);
    defer steps.~init();
    for (w of walks.items) { found.append(linked.list_targets_below(w.file, w.is_read_by_require, &steps)?)?; }
    let listed = std.AutoHashMap(u32, void).init(allocator);
    defer listed.deinit();
    for (*p of prefixes.items) {
        const w_opt = p.walk();
        let walked: []const FileId = EMPTY_FILE_IDS[0..0];
        if (w := w_opt) { if (at := binarySearchWalkKey(walks.items, w)) { walked = found.items[at].items; } }
        if (walked.len == 0 && p.chain.targets_behind_walk.items.len == 0) continue;
        listed.clearRetainingCapacity();
        for (t of p.chain.targets.items) { listed.put(t.raw, {})?; }
        for (t of walked) {
            const gop = listed.getOrPut(t.raw)?;
            if (!gop.found_existing) p.chain.targets.append(t)?;
        }
        for (t of p.chain.targets_behind_walk.items) {
            const gop = listed.getOrPut(t.raw)?;
            if (!gop.found_existing) p.chain.targets.append(t)?;
        }
        p.chain.targets_behind_walk.clearRetainingCapacity();
    }
    let out = std.array_list.Managed(PrefixOutput).init(allocator);
    errdefer {
        for (*o of out.items) { o.~init(); }
        out.deinit();
    }
    for (p of prefixes.items) {
        let facades = std.array_list.Managed(ModuleRef).init(allocator);
        errdefer facades.deinit();
        for (target of p.chain.targets.items) {
            const runs_in_its_turn = !p.is_read_by_require
                && graph.plan.order.is_imported_as_es_module.items[@as(usize, target.raw)];
            if (runs_in_its_turn) continue;
            const file_ref = ModuleRef{ File: target };
            const fac_ref = facade(graph, file_ref) ?? file_ref;
            facades.append(fac_ref)?;
        }
        out.append(PrefixOutput{ root: p.root, facades: move facades })?;
    }
    return out;
}
fn settle_requests(
    allocator: std.mem.Allocator,
    graph: auto,
    prefixes: []const PrefixOutput,
    data_files: *const LinkedFiles,
): SettledRequests! {
    let requests = std.array_list.Managed(PlanModuleRequest).init(allocator);
    errdefer requests.deinit();
    let ranges = std.AutoHashMap(ModuleRef, RangeU32).init(allocator);
    errdefer ranges.deinit();
    let entries = find_entries_of_cycles(allocator, graph, data_files)?;
    defer entries.deinit();
    let data_prefixes = collect_prefixes_of(allocator, graph, entries.items, data_files, false)?;
    defer {
        for (*dp of data_prefixes.items) { dp.~init(); }
        data_prefixes.deinit();
    }
    let prefix_idx: usize = 0;
    let data_idx: usize = 0;
    for (file of graph.record_files()) {
        const module = ModuleRef{ File: file };
        if (!is_es_module_of_program(graph, file)) continue;
        const start = requests.items.len;
        if (is_prefix_root(graph, file)) {
            const p = prefixes[prefix_idx];
            prefix_idx += 1;
            for (fac of p.facades.items) { requests.append(PlanModuleRequest.hoisted_import(fac))?; }
            if (checks_of(graph, file).len > 0) { requests.append(PlanModuleRequest.hoisted_import(ModuleRef{ Check: file }))?; }
        }
        if (data_idx < data_prefixes.items.len && data_prefixes.items[data_idx].root.raw == file.raw) {
            for (fac of data_prefixes.items[data_idx].facades.items) { requests.append(PlanModuleRequest.hoisted_import(fac))?; }
            data_idx += 1;
        }
        const written = graph.requests(file);
        let has_facade = false;
        for (req of written) {
            if (req.kind() == .Import && facade(graph, req.target) != null) {
                has_facade = true;
                break;
            }
        }
        if (requests.items.len == start && !has_facade) continue;
        for (req of written) {
            switch (req.kind()) {
                .Import => {
                    let updated = req;
                    if (fac := facade(graph, req.target)) { updated.target = fac; }
                    requests.append(updated)?;
                }
                .Require => requests.append(req)?,
            }
        }
        ranges.put(module, RangeU32{
            start: @as(u32, @intCast(start)),
            end: @as(u32, @intCast(requests.items.len)),
        })?;
    }
    for (fac_file of graph.record_files()) {
        const file_ref = ModuleRef{ File: fac_file };
        if (facade(graph, file_ref) == null) continue;
        const start = @as(u32, @intCast(requests.items.len));
        requests.append(PlanModuleRequest.require(file_ref, !half(graph, file_ref)))?;
        let deps = facade_dependencies(allocator, graph, fac_file)?;
        defer deps.deinit();
        for (owner of deps.items) {
            const owner_ref = ModuleRef{ File: owner };
            const completes = !half(graph, owner_ref);
            requests.append(PlanModuleRequest.require(ModuleRef{ Facade: owner }, completes))?;
        }
        ranges.put(ModuleRef{ Facade: fac_file }, RangeU32{
            start: start,
            end: @as(u32, @intCast(requests.items.len)),
        })?;
    }
    return SettledRequests{ requests: move requests, ranges: move ranges };
}
