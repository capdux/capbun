// Source: bun-v1.5.0 src/aot/known_helpers/held_early.rs | Eco: decouple

import table from "../builtins/table.cp";

pub const RuntimeModule = table.RuntimeModule;

pub struct FileId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct HostModuleId { raw: u32 = 0 }
pub enum ImportSiteKind: u8 { StaticImport, ImportCall, ImportEquals, Require, ImportMetaRequire, RequireByTestRunner, RequireResolve, ImportMetaResolve, GetBuiltinModule, MockModule, ImportByTestRunner }
pub struct ImportSite { kind: ImportSiteKind }
pub union(enum) ComputedTargets { Modules: []const FileId, All: void, Other: void }
pub union(enum) CodeAnswer { None: void, File: FileId, HostModule: HostModuleId, Computed: ComputedTargets }
pub struct FileAnalysis { import_sites: []const ImportSite }
pub struct CompiledFile { analysis: FileAnalysis, code_answers: []const CodeAnswer }

pub struct Files {
    module_count: usize, compiled_list: []const FileId, compiled_by_id: []const (CompiledFile?), unknown_name_targets: []const FileId,
    fn compiled_files(): []const FileId { return _.compiled_list; }
    fn compiled(file: FileId): CompiledFile? { return if (file.idx() < _.compiled_by_id.len) _.compiled_by_id[file.idx()] else null; }
}

enum Load: u8 { AheadOfTheBody, AtACall, NotInTime }

fn classify(kind: ImportSiteKind, bodies_may_drain_jobs: bool): Load {
    return switch (kind) {
        .ImportCall => if (bodies_may_drain_jobs) .AtACall else .NotInTime,
        .ImportEquals, .Require, .ImportMetaRequire, .RequireByTestRunner => .AtACall,
        .RequireResolve, .ImportMetaResolve, .GetBuiltinModule, .MockModule, .ImportByTestRunner => .NotInTime,
        .StaticImport => .AheadOfTheBody,
    };
}

pub fn imports_drain_microtasks(files: *const Files): bool {
    for (file of files.compiled_files()) {
        if (compiled := files.compiled(file)) {
            for (answer of compiled.code_answers) {
                switch (answer) { .HostModule id => { if (RuntimeModule.from_registry_id(id.raw) == .BunJsc) return true; }, else => {} }
            }
        }
    }
    return false;
}

pub struct LoadOrder {
    is_held_early_flags: std.array_list.Managed(bool), component_of: std.array_list.Managed(u32), is_loaded_behind_others: std.array_list.Managed(bool),
    ~init() { _.is_held_early_flags.deinit(); _.component_of.deinit(); _.is_loaded_behind_others.deinit(); }
    fn is_held_early(file: FileId): bool { return _.is_held_early_flags.items[file.idx()]; }
    /// Whether the head of `imported`, a file that `importer` imports, has run before the body of `importer` runs.
    fn runs_ahead(imported: FileId, importer: FileId): bool {
        if (imported.idx() >= _.component_of.items.len) return false;
        const ic: u32? = _.component_of.items[imported.idx()];
        const mc: u32? = if (importer.idx() < _.component_of.items.len) _.component_of.items[importer.idx()] else null;
        return ic != null && ic != mc && (!_.is_held_early(importer) || !_.is_loaded_behind_others.items[imported.idx()]);
    }
}

fn compute_sccs(allocator: std.mem.Allocator, graph: []const std.array_list.Managed(u32), comp_of: *std.array_list.Managed(u32), comp_sizes: *std.array_list.Managed(usize))! {
    const n = graph.len;
    const UNV: u32 = 0xFFFF_FFFF;
    let idx_of = std.array_list.Managed(u32).init(allocator); defer idx_of.deinit();
    let low = std.array_list.Managed(u32).init(allocator); defer low.deinit();
    let on_stk = std.array_list.Managed(bool).init(allocator); defer on_stk.deinit();
    let stk = std.array_list.Managed(u32).init(allocator); defer stk.deinit();
    let cv = std.array_list.Managed(u32).init(allocator); defer cv.deinit();
    let ci = std.array_list.Managed(usize).init(allocator); defer ci.deinit();
    idx_of.appendNTimes(UNV, n)?; low.appendNTimes(0, n)?; on_stk.appendNTimes(false, n)?; comp_of.appendNTimes(0, n)?;
    let next_idx: u32 = 0; let s: usize = 0;
    while (s < n) : (s += 1) {
        if (idx_of.items[s] != UNV) continue;
        idx_of.items[s] = next_idx; low.items[s] = next_idx; next_idx += 1;
        stk.append(u32(s))?; on_stk.items[s] = true; cv.append(u32(s))?; ci.append(0)?;
        while (cv.items.len > 0) {
            const top = cv.items.len - 1; const v = usize(cv.items[top]); const ei = ci.items[top];
            if (ei < graph[v].items.len) {
                ci.items[top] = ei + 1;
                const w = usize(graph[v].items[ei]);
                if (w >= n) continue;
                if (idx_of.items[w] == UNV) {
                    idx_of.items[w] = next_idx; low.items[w] = next_idx; next_idx += 1;
                    stk.append(u32(w))?; on_stk.items[w] = true; cv.append(u32(w))?; ci.append(0)?;
                } else if (on_stk.items[w] && idx_of.items[w] < low.items[v]) { low.items[v] = idx_of.items[w]; }
            } else {
                * = cv.pop(); * = ci.pop();
                if (cv.items.len > 0) { const p = usize(cv.items[cv.items.len - 1]); if (low.items[v] < low.items[p]) low.items[p] = low.items[v]; }
                if (low.items[v] == idx_of.items[v]) {
                    const cid = u32(comp_sizes.items.len); let cnt: usize = 0;
                    while (stk.items.len > 0) {
                        const popped = stk.pop().?; on_stk.items[usize(popped)] = false; comp_of.items[usize(popped)] = cid; cnt += 1;
                        if (usize(popped) == v) break;
                    }
                    comp_sizes.append(cnt)?;
                }
            }
        }
    }
}

pub fn find_load_order(allocator: std.mem.Allocator, files: *const Files): LoadOrder! {
    const file_count = files.module_count;
    const bodies_may_drain_jobs = imports_drain_microtasks(files);
    let all = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer { for (*list of all.items) list.deinit(); all.deinit(); }
    let ahead = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer { for (*list of ahead.items) list.deinit(); ahead.deinit(); }
    let i: usize = 0;
    while (i < file_count) : (i += 1) { all.append(std.array_list.Managed(u32).init(allocator))?; ahead.append(std.array_list.Managed(u32).init(allocator))?; }
    let held = std.array_list.Managed(bool).init(allocator); errdefer held.deinit(); held.appendNTimes(false, file_count)?;
    for (file of files.compiled_files()) {
        const compiled = files.compiled(file) ?? return error.MissingCompiledFile;
        const n = @min(compiled.analysis.import_sites.len, compiled.code_answers.len);
        let idx: usize = 0;
        while (idx < n) : (idx += 1) {
            const load = classify(compiled.analysis.import_sites[idx].kind, bodies_may_drain_jobs);
            if (load == .NotInTime) continue;
            switch (compiled.code_answers[idx]) {
                .File loaded => {
                    all.items[file.idx()].append(loaded.raw)?;
                    if (load == .AheadOfTheBody) ahead.items[file.idx()].append(loaded.raw)?;
                    if (load == .AtACall) held.items[loaded.idx()] = true;
                },
                .Computed comp => switch (comp) {
                    .Modules mod_files => { for (loaded of mod_files) { all.items[file.idx()].append(loaded.raw)?; if (load == .AheadOfTheBody) ahead.items[file.idx()].append(loaded.raw)?; if (load == .AtACall) held.items[loaded.idx()] = true; } },
                    .All => {
                        let ah = std.array_list.Managed(bool).init(allocator); errdefer ah.deinit(); ah.appendNTimes(true, file_count)?;
                        let ab = std.array_list.Managed(bool).init(allocator); errdefer ab.deinit(); ab.appendNTimes(true, file_count)?;
                        held.deinit();
                        return LoadOrder{ is_held_early_flags: move ah, component_of: std.array_list.Managed(u32).init(allocator), is_loaded_behind_others: move ab };
                    },
                    .Other => {},
                },
                else => {},
            }
        }
    }
    let comp_of = std.array_list.Managed(u32).init(allocator); errdefer comp_of.deinit();
    let comp_sizes = std.array_list.Managed(usize).init(allocator); defer comp_sizes.deinit();
    compute_sccs(allocator, all.items, *comp_of, *comp_sizes)?;
    let fidx: usize = 0;
    while (fidx < all.items.len) : (fidx += 1) {
        let self_loop = false;
        for (target of all.items[fidx].items) { if (target == u32(fidx)) { self_loop = true; break; } }
        if (comp_sizes.items[usize(comp_of.items[fidx])] > 1 || self_loop) held.items[fidx] = true;
    }
    for (loaded of files.unknown_name_targets) { if (loaded.idx() < held.items.len) held.items[loaded.idx()] = true; }
    let pending = std.array_list.Managed(u32).init(allocator); defer pending.deinit();
    let pidx: usize = 0;
    while (pidx < held.items.len) : (pidx += 1) { if (held.items[pidx]) pending.append(u32(pidx))?; }
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        for (target of ahead.items[usize(file)].items) { if (!held.items[usize(target)]) { held.items[usize(target)] = true; pending.append(target)?; } }
    }
    let behind = std.array_list.Managed(bool).init(allocator); errdefer behind.deinit();
    for (list of ahead.items) behind.append(list.items.len > 0)?;
    return LoadOrder{ is_held_early_flags: move held, component_of: move comp_of, is_loaded_behind_others: move behind };
}
