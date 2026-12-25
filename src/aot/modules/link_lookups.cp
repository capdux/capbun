// Source: bun-v1.5.0 src/aot/modules/link_lookups.rs | Eco: decouple

import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";

pub const ModuleRequestKind = ir_gen.ModuleRequestKind;
pub const FileId = load_proj.FileId;
pub const ModuleRequest = bindings_mod.ModuleRequest;
pub const RequiredName = bindings_mod.RequiredName;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const ModuleFailureId = failures_mod.ModuleFailureId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ModuleKind = interop_mod.ModuleKind;
pub const SyntheticExportRule = interop_mod.SyntheticExportRule;

const ANSWERS_IN_A_MASK: u32 = 64;

pub struct FileEdge { from: FileId, to: FileId }
pub struct UnreachableBuiltin { importer: FileId, module: ModuleRef }
pub struct CheckedCopyEntry { copy: SyntheticExportId, failure: ModuleFailureId }

pub struct KeepsRequestFn {
    ctx: *!?,
    call_fn: *const fn (*!?, ModuleRef, *const ModuleRequest): bool,
    fn keeps(module: ModuleRef, req: *const ModuleRequest): bool { return _.call_fn(_.ctx, module, req); }
}

pub struct ModuleGraphLookupView {
    ctx: *!?,
    file_count: usize,
    record_files: []const FileId,
    failure_count: usize,
    requests_fn: *const fn (*!?, FileId): []const ModuleRequest,
    required_names_fn: *const fn (*!?, FileId): []const RequiredName,
    has_record_fn: *const fn (*!?, FileId): bool,
    export_rule_fn: *const fn (*!?, ModuleRef): SyntheticExportRule,
    module_kind_fn: *const fn (*!?, FileId): ModuleKind,
    roots_left_to_loader_fn: *const fn (*!?): []const FileId,
    checked_copies_fn: *const fn (*!?, FileId): []const CheckedCopyEntry,
    copies_fn: *const fn (*!?, FileId): []const SyntheticExportId,
    failure_importer_fn: *const fn (*!?, ModuleFailureId): FileId,
}

struct Edge { target: FileId, is_dropped: bool }
struct Lookup { importer: FileId, answer: u32 }
struct ReachedStep { source: FileId, is_dropped: bool }
struct QueueItem { file: FileId, step: ReachedStep? }

struct SccResult {
    component_of: std.array_list.Managed(u32),
    components: std.array_list.Managed(std.array_list.Managed(usize)),
    ~init() { _.component_of.deinit(); for (*c of _.components.items) c.deinit(); _.components.deinit(); }
}

fn computeScc(allocator: std.mem.Allocator, adj: []const std.array_list.Managed(u32)): SccResult! {
    const n = adj.len;
    const UNVISITED: u32 = std.math.maxInt(u32);
    let idx_arr = std.array_list.Managed(u32).init(allocator); defer idx_arr.deinit();
    let low = std.array_list.Managed(u32).init(allocator); defer low.deinit();
    let on_stk = std.array_list.Managed(bool).init(allocator); defer on_stk.deinit();
    let next_e = std.array_list.Managed(usize).init(allocator); defer next_e.deinit();
    let comp_of = std.array_list.Managed(u32).init(allocator); errdefer comp_of.deinit();
    let comps = std.array_list.Managed(std.array_list.Managed(usize)).init(allocator);
    errdefer { for (*c of comps.items) c.deinit(); comps.deinit(); }
    idx_arr.resize(n)?; low.resize(n)?; on_stk.resize(n)?; next_e.resize(n)?; comp_of.resize(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) { idx_arr.items[i] = UNVISITED; low.items[i] = 0; on_stk.items[i] = false; next_e.items[i] = 0; comp_of.items[i] = 0; }
    let t_stk = std.array_list.Managed(usize).init(allocator); defer t_stk.deinit();
    let d_stk = std.array_list.Managed(usize).init(allocator); defer d_stk.deinit();
    let next_idx: u32 = 0;
    let start: usize = 0;
    while (start < n) : (start += 1) {
        if (idx_arr.items[start] != UNVISITED) continue;
        idx_arr.items[start] = next_idx; low.items[start] = next_idx; next_idx += 1;
        on_stk.items[start] = true; t_stk.append(start)?; d_stk.append(start)?;
        while (d_stk.items.len > 0) {
            const v = d_stk.items[d_stk.items.len - 1];
            const edges = adj[v].items;
            if (next_e.items[v] < edges.len) {
                const w = @as(usize, edges[next_e.items[v]]); next_e.items[v] += 1;
                if (idx_arr.items[w] == UNVISITED) {
                    idx_arr.items[w] = next_idx; low.items[w] = next_idx; next_idx += 1;
                    on_stk.items[w] = true; t_stk.append(w)?; d_stk.append(w)?;
                } else if (on_stk.items[w] && idx_arr.items[w] < low.items[v]) { low.items[v] = idx_arr.items[w]; }
            } else {
                * = d_stk.pop();
                if (d_stk.items.len > 0) { const p = d_stk.items[d_stk.items.len - 1]; if (low.items[v] < low.items[p]) low.items[p] = low.items[v]; }
                if (low.items[v] == idx_arr.items[v]) {
                    const cid = u32(comps.items.len);
                    let comp = std.array_list.Managed(usize).init(allocator); errdefer comp.deinit();
                    while (true) { const w = t_stk.pop().?; on_stk.items[w] = false; comp_of.items[w] = cid; comp.append(w)?; if (w == v) break; }
                    comps.append(comp)?;
                }
            }
        }
    }
    return SccResult{ component_of: move comp_of, components: move comps };
}

fn containsFile(slice: []const FileId, target: FileId): bool {
    for (f of slice) { if (f.raw == target.raw) return true; }
    return false;
}
fn lessLookup(_: void, a: Lookup, b: Lookup): bool { return a.answer < b.answer; }

struct ImportEdges {
    allocator: std.mem.Allocator,
    by_importer: std.array_list.Managed(std.array_list.Managed(Edge)),
    is_behind_dropped_edge: std.array_list.Managed(bool),

    ~init() { for (*list of _.by_importer.items) list.deinit(); _.by_importer.deinit(); _.is_behind_dropped_edge.deinit(); }

    static fn collect(allocator: std.mem.Allocator, graph: *const ModuleGraphLookupView, keeps: KeepsRequestFn): ImportEdges! {
        let by_imp = std.array_list.Managed(std.array_list.Managed(Edge)).init(allocator);
        errdefer { for (*list of by_imp.items) list.deinit(); by_imp.deinit(); }
        let i: usize = 0; while (i < graph.file_count) : (i += 1) by_imp.append(std.array_list.Managed(Edge).init(allocator))?;
        let pending = std.array_list.Managed(FileId).init(allocator); defer pending.deinit();
        for (importer of graph.record_files) {
            for (req of graph.requests_fn(graph.ctx, importer)) {
                const target = switch (req.target) { .File t => t, else => continue };
                if (req.kind() != .Import) continue;
                const is_dropped = !keeps.keeps(ModuleRef{ File: importer }, &req);
                by_imp.items[@as(usize, importer.raw)].append(Edge{ target: target, is_dropped: is_dropped })?;
                if (is_dropped) pending.append(target)?;
            }
        }
        let is_behind = std.array_list.Managed(bool).init(allocator); errdefer is_behind.deinit();
        is_behind.resize(graph.file_count)?; for (*b of is_behind.items) b.* = false;
        while (file := pending.pop()) {
            const idx = @as(usize, file.raw);
            if (!is_behind.items[idx]) { is_behind.items[idx] = true; for (edge of by_imp.items[idx].items) pending.append(edge.target)?; }
        }
        return ImportEdges{ allocator: allocator, by_importer: move by_imp, is_behind_dropped_edge: move is_behind };
    }

    fn mayBecomeUnreachable(importer: FileId, answer: []const FileId): bool {
        let may_lose = false;
        for (f of answer) { if (_.is_behind_dropped_edge.items[@as(usize, f.raw)]) { may_lose = true; break; } }
        if (!may_lose) return false;
        for (edge of _.by_importer.items[@as(usize, importer.raw)].items) { if (!edge.is_dropped && containsFile(answer, edge.target)) return false; }
        return true;
    }

    fn findCutOff(allocator: std.mem.Allocator, lookups: []Lookup, answers: []const []const FileId): (std.array_list.Managed(Lookup))! {
        if (lookups.len == 0) return std.array_list.Managed(Lookup).init(allocator);
        let cut_off = std.array_list.Managed(Lookup).init(allocator); errdefer cut_off.deinit();
        std.mem.sort(Lookup, lookups, {}, lessLookup);
        let kept = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        defer { for (*k of kept.items) k.deinit(); kept.deinit(); }
        let fi: usize = 0;
        while (fi < _.by_importer.items.len) : (fi += 1) {
            let list = std.array_list.Managed(u32).init(allocator); errdefer list.deinit();
            for (edge of _.by_importer.items[fi].items) { if (!edge.is_dropped) list.append(edge.target.raw)?; }
            kept.append(list)?;
        }
        let scc = computeScc(allocator, kept.items)?;
        let reached = std.array_list.Managed(u64).init(allocator); defer reached.deinit();
        reached.resize(scc.components.items.len)?;
        let start: usize = 0;
        while (start < lookups.len) {
            const mask_idx = lookups[start].answer / ANSWERS_IN_A_MASK;
            let end = start + 1;
            while (end < lookups.len && lookups[end].answer / ANSWERS_IN_A_MASK == mask_idx) : (end += 1) {}
            for (*r of reached.items) r.* = 0;
            const first = mask_idx * ANSWERS_IN_A_MASK;
            let bit: u32 = 0;
            while (bit < ANSWERS_IN_A_MASK && @as(usize, first + bit) < answers.len) : (bit += 1) {
                const shift: u6 = @intCast(bit);
                for (file of answers[@as(usize, first + bit)]) reached.items[@as(usize, scc.component_of.items[@as(usize, file.raw)])] |= (@as(u64, 1) << shift);
            }
            let cid: usize = 0;
            while (cid < scc.components.items.len) : (cid += 1) {
                let acc: u64 = reached.items[cid];
                for (member of scc.components.items[cid].items) {
                    for (target of kept.items[member].items) acc |= reached.items[@as(usize, scc.component_of.items[@as(usize, target)])];
                }
                reached.items[cid] = acc;
            }
            for (lookup of lookups[start..end]) {
                const comp = @as(usize, scc.component_of.items[@as(usize, lookup.importer.raw)]);
                const shift: u6 = @intCast(lookup.answer - first);
                if (((reached.items[comp] >> shift) & 1) == 0) cut_off.append(lookup)?;
            }
            start = end;
        }
        return move cut_off;
    }

    fn markFilesLinkedFrom(allocator: std.mem.Allocator, root: FileId): (std.array_list.Managed(bool))! {
        let is_linked = std.array_list.Managed(bool).init(allocator); errdefer is_linked.deinit();
        is_linked.resize(_.by_importer.items.len)?; for (*b of is_linked.items) b.* = false;
        let pending = std.array_list.Managed(FileId).init(allocator); defer pending.deinit();
        pending.append(root)?;
        while (file := pending.pop()) {
            const idx = @as(usize, file.raw);
            if (!is_linked.items[idx]) {
                is_linked.items[idx] = true;
                for (edge of _.by_importer.items[idx].items) { if (!edge.is_dropped) pending.append(edge.target)?; }
            }
        }
        return move is_linked;
    }

    fn findDroppedEdgesTo(allocator: std.mem.Allocator, importer: FileId, answer: []const FileId): (std.array_list.Managed(FileEdge))! {
        let dropped = std.array_list.Managed(FileEdge).init(allocator);
        errdefer dropped.deinit();
        let found_direct = false;
        for (edge of _.by_importer.items[@as(usize, importer.raw)].items) {
            if (containsFile(answer, edge.target)) { dropped.append(FileEdge{ from: importer, to: edge.target })?; found_direct = true; break; }
        }
        if (!found_direct) {
            let reached_by = std.AutoHashMap(u32, ReachedStep).init(allocator); defer reached_by.deinit();
            let front_q = std.array_list.Managed(QueueItem).init(allocator); defer front_q.deinit();
            let back_q = std.array_list.Managed(QueueItem).init(allocator); defer back_q.deinit();
            let back_head: usize = 0;
            front_q.append(QueueItem{ file: importer, step: null })?;
            while (front_q.items.len > 0 || back_head < back_q.items.len) {
                const item = if (front_q.items.len > 0) front_q.pop().? else blk: { const it = back_q.items[back_head]; back_head += 1; break :blk it; };
                if (reached_by.contains(item.file.raw) || (item.file.raw == importer.raw && item.step != null)) continue;
                if (st := item.step) reached_by.put(item.file.raw, st)?;
                if (containsFile(answer, item.file)) {
                    let target = item.file;
                    while (st := reached_by.get(target.raw)) { if (st.is_dropped) dropped.append(FileEdge{ from: st.source, to: target })?; target = st.source; }
                    break;
                }
                for (edge of _.by_importer.items[@as(usize, item.file.raw)].items) {
                    const next = QueueItem{ file: edge.target, step: ReachedStep{ source: item.file, is_dropped: edge.is_dropped } };
                    if (edge.is_dropped) back_q.append(next)? else front_q.append(next)?;
                }
            }
        }
        return move dropped;
    }
}

fn isAlive(left_out_files: []const FileId, file: FileId): bool {
    let lo: usize = 0;
    let hi: usize = left_out_files.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (left_out_files[mid].raw == file.raw) return false;
        if (left_out_files[mid].raw < file.raw) lo = mid + 1 else hi = mid;
    }
    return true;
}

pub fn findImportsOfLookups(
    allocator: std.mem.Allocator, graph: *const ModuleGraphLookupView, left_out_files: []const FileId, keeps: KeepsRequestFn,
): (std.AutoHashMap(FileEdge, void))! {
    let edges = ImportEdges.collect(allocator, graph, keeps)?;
    let needed = std.AutoHashMap(FileEdge, void).init(allocator);
    errdefer needed.deinit();
    addImportsOfRequiredNames(allocator, graph, &edges, left_out_files, &needed)?;
    addImportsOfCheckedNames(allocator, graph, &edges, left_out_files, &needed)?;
    return move needed;
}

pub fn findUnreachableBuiltins(
    allocator: std.mem.Allocator, graph: *const ModuleGraphLookupView, left_out_files: []const FileId, keeps: KeepsRequestFn,
): (std.array_list.Managed(UnreachableBuiltin))! {
    let modules = std.array_list.Managed(ModuleRef).init(allocator); defer modules.deinit();
    let lookups = std.array_list.Managed(Lookup).init(allocator); defer lookups.deinit();
    for (importer of graph.record_files) {
        if (!isAlive(left_out_files, importer)) continue;
        for (req of graph.required_names_fn(graph.ctx, importer)) {
            const is_rt = switch (req.module) { .Runtime => true, else => false };
            if (!is_rt) continue;
            let requested = false;
            for (mreq of graph.requests_fn(graph.ctx, importer)) {
                if (mreq.kind() == .Import && mreq.target.eql(req.module) && keeps.keeps(ModuleRef{ File: importer }, &mreq)) { requested = true; break; }
            }
            if (requested) continue;
            let answer: u32 = 0; let found = false; let mi: usize = 0;
            while (mi < modules.items.len) : (mi += 1) { if (modules.items[mi].eql(req.module)) { answer = u32(mi); found = true; break; } }
            if (!found) { answer = u32(modules.items.len); modules.append(req.module)?; }
            lookups.append(Lookup{ importer: importer, answer: answer })?;
        }
    }
    if (lookups.items.len == 0) return std.array_list.Managed(UnreachableBuiltin).init(allocator);
    let requesters = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer { for (*r of requesters.items) r.deinit(); requesters.deinit(); }
    let mi: usize = 0; while (mi < modules.items.len) : (mi += 1) requesters.append(std.array_list.Managed(FileId).init(allocator))?;
    for (importer of graph.record_files) {
        for (mreq of graph.requests_fn(graph.ctx, importer)) {
            if (mreq.kind() != .Import || !keeps.keeps(ModuleRef{ File: importer }, &mreq)) continue;
            let idx: usize = 0;
            while (idx < modules.items.len) : (idx += 1) { if (modules.items[idx].eql(mreq.target)) { requesters.items[idx].append(importer)?; break; } }
        }
    }
    let answers = std.array_list.Managed([]const FileId).init(allocator); defer answers.deinit();
    for (r of requesters.items) answers.append(r.items)?;
    let edges = ImportEdges.collect(allocator, graph, keeps)?;
    let cut_off = edges.findCutOff(allocator, lookups.items, answers.items)?;
    let out = std.array_list.Managed(UnreachableBuiltin).init(allocator); errdefer out.deinit();
    for (lookup of cut_off.items) out.append(UnreachableBuiltin{ importer: lookup.importer, module: modules.items[@as(usize, lookup.answer)] })?;
    return move out;
}

fn addImportsOfRequiredNames(
    allocator: std.mem.Allocator, graph: *const ModuleGraphLookupView, edges: *const ImportEdges,
    left_out_files: []const FileId, needed: *std.AutoHashMap(FileEdge, void),
)! {
    let index_by_exp = std.AutoHashMap(u32, u32).init(allocator); defer index_by_exp.deinit();
    let exporters = std.array_list.Managed([1]FileId).init(allocator); defer exporters.deinit();
    let lookups = std.array_list.Managed(Lookup).init(allocator); defer lookups.deinit();
    for (importer of graph.record_files) {
        if (!isAlive(left_out_files, importer)) continue;
        for (req of graph.required_names_fn(graph.ctx, importer)) {
            const exporter = switch (req.module) { .File f => f, else => continue };
            const always_looked = !req.is_found_unless_mocked || graph.export_rule_fn(graph.ctx, req.module) == .RuntimeModule;
            const single: [1]FileId = [ exporter ];
            if (exporter.raw != importer.raw && graph.has_record_fn(graph.ctx, exporter)
                && isAlive(left_out_files, exporter) && always_looked && edges.mayBecomeUnreachable(importer, single[0..1])) {
                const gop = index_by_exp.getOrPut(exporter.raw)?;
                if (!gop.found_existing) { gop.value_ptr.* = u32(exporters.items.len); exporters.append(single)?; }
                lookups.append(Lookup{ importer: importer, answer: gop.value_ptr.* })?;
            }
        }
    }
    let answers = std.array_list.Managed([]const FileId).init(allocator); defer answers.deinit();
    for (*e of exporters.items) answers.append(e[0..1])?;
    let cut_off = edges.findCutOff(allocator, lookups.items, answers.items)?;
    for (lookup of cut_off.items) {
        let dropped = edges.findDroppedEdgesTo(allocator, lookup.importer, answers.items[@as(usize, lookup.answer)])?;
        for (d of dropped.items) needed.put(d, {})?;
    }
}

fn addImportsOfCheckedNames(
    allocator: std.mem.Allocator, graph: *const ModuleGraphLookupView, edges: *const ImportEdges,
    left_out_files: []const FileId, needed: *std.AutoHashMap(FileEdge, void),
)! {
    let roots = std.array_list.Managed(FileId).init(allocator); defer roots.deinit();
    for (root of graph.roots_left_to_loader_fn(graph.ctx)) {
        if (isAlive(left_out_files, root) && graph.checked_copies_fn(graph.ctx, root).len > 0) roots.append(root)?;
    }
    if (roots.items.len == 0) return;
    let facades = std.AutoHashMap(u32, std.array_list.Managed(FileId)).init(allocator);
    defer { let it = facades.valueIterator(); while (v := it.next()) v.deinit(); facades.deinit(); }
    for (file of graph.record_files) {
        if (isAlive(left_out_files, file) && graph.module_kind_fn(graph.ctx, file) == .CommonJs) {
            for (copy of graph.copies_fn(graph.ctx, file)) {
                const gop = facades.getOrPut(copy.raw)?;
                if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(FileId).init(allocator);
                gop.value_ptr.append(file)?;
            }
        }
    }
    let ans_by_copy = std.AutoHashMap(u32, u32).init(allocator); defer ans_by_copy.deinit();
    let answers = std.array_list.Managed([]const FileId).init(allocator); defer answers.deinit();
    let lookups = std.array_list.Managed(Lookup).init(allocator); defer lookups.deinit();
    let is_listed = std.array_list.Managed(bool).init(allocator); defer is_listed.deinit();
    is_listed.resize(graph.failure_count)?;
    for (*b of is_listed.items) b.* = false;
    for (root of roots.items) {
        for (entry of graph.checked_copies_fn(graph.ctx, root)) {
            const fidx = @as(usize, entry.failure.raw);
            if (is_listed.items[fidx]) continue;
            is_listed.items[fidx] = true;
            const importer = graph.failure_importer_fn(graph.ctx, entry.failure);
            if (flist := facades.get(entry.copy.raw)) {
                if (isAlive(left_out_files, importer) && edges.mayBecomeUnreachable(importer, flist.items)) {
                    const gop = ans_by_copy.getOrPut(entry.copy.raw)?;
                    if (!gop.found_existing) { gop.value_ptr.* = u32(answers.items.len); answers.append(flist.items)?; }
                    lookups.append(Lookup{ importer: importer, answer: gop.value_ptr.* })?;
                }
            }
        }
    }
    let cut_off = edges.findCutOff(allocator, lookups.items, answers.items)?;
    if (cut_off.items.len == 0) return;
    for (root of roots.items) {
        let is_linked = edges.markFilesLinkedFrom(allocator, root)?;
        for (entry of graph.checked_copies_fn(graph.ctx, root)) {
            const importer = graph.failure_importer_fn(graph.ctx, entry.failure);
            const ans_idx = ans_by_copy.get(entry.copy.raw) ?? continue;
            let was_cut = false;
            for (c of cut_off.items) { if (c.importer.raw == importer.raw && c.answer == ans_idx) { was_cut = true; break; } }
            if (!was_cut) continue;
            const flist = answers.items[@as(usize, ans_idx)];
            let any_linked = false;
            for (f of flist) { if (is_linked.items[@as(usize, f.raw)]) { any_linked = true; break; } }
            if (is_linked.items[@as(usize, importer.raw)] && !any_linked) {
                let dropped = edges.findDroppedEdgesTo(allocator, importer, flist)?;
                for (d of dropped.items) needed.put(d, {})?;
            }
        }
    }
}
