// Source: bun-v1.5.0 src/bundler/barrel_imports.rs | Eco: decouple
//! Barrel optimization: detect pure re-export barrel files and defer loading.

const log = Output.scoped(.barrel, .hidden);

pub type string = []const u8;
const DedupFallback = bun.StringArrayHashMapUnmanaged(string);

struct DeinitGuard<T> {
    ptr: (*T!)? = null,

    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(); }
        }
    }
}

struct DeinitWithAllocGuard<T> {
    ptr: (*T!)? = null,
    alloc: std.mem.Allocator,

    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(_.alloc); }
        }
    }
}

pub union(enum) RequestedExports {
    all: void,
    partial: bun.StringArrayHashMapUnmanaged(void),
}

pub struct BarrelExportResolution {
    import_record_index: u32,
    /// The original alias in the source module (e.g. "d" for `export { d as c }`)
    original_alias: ([]const u8)?,
    /// True when the underlying import is `import * as ns` — propagation
    /// through this export must treat the target as needing all exports.
    alias_is_star: bool,
}

/// Look up an export name → import_record_index by chasing
/// named_exports[alias].ref through named_imports.
/// Also returns the original alias from the source module for BFS propagation.
fn resolveBarrelExport(alias: []const u8, named_exports: JSAst.NamedExports, named_imports: JSAst.NamedImports): BarrelExportResolution? {
    const export_entry_opt = named_exports.get(alias);
    if (export_entry_opt == null) return null;
    const export_entry = export_entry_opt.?;
    const import_entry_opt = named_imports.get(export_entry.ref);
    if (import_entry_opt == null) return null;
    const import_entry = import_entry_opt.?;
    return BarrelExportResolution{
        import_record_index: import_entry.import_record_index,
        original_alias: import_entry.alias,
        alias_is_star: import_entry.alias_is_star,
    };
}

/// Analyze a parsed file to determine if it's a barrel and mark unneeded
/// import records as is_unused so they won't be resolved. Runs BEFORE resolution.
///
/// A file qualifies as a barrel if:
/// 1. It has `sideEffects: false` or is in `optimize_imports`, AND
/// 2. All named exports are re-exports (no local definitions), AND
/// 3. It is not an export star target of another barrel.
///
/// Export * records are never deferred (always resolved) to avoid circular races.
pub fn applyBarrelOptimization(client: *BundleV2, parse_result: *ParseTask.Result) {
    bun.handleOom(applyBarrelOptimizationImpl(client, parse_result));
}

fn applyBarrelOptimizationImpl(client: *BundleV2, parse_result: *ParseTask.Result)! {
    const result = &parse_result.value.success;
    const ast = &result.ast;
    const source_index = result.source.index.get();

    let is_explicit = false;
    if (oi := client.transpiler.options.optimize_imports) {
        is_explicit = oi.map.contains(result.package_name);
    }
    const is_side_effects_false = result.side_effects == .no_side_effects__package_json;
    if (!is_explicit && !is_side_effects_false) return;
    // An entry point's exports are the public interface of the build. No file
    // imports an entry point, so nothing seeds `requested_exports` for it and a
    // deferred record would never be un-deferred.
    for (ep of client.graph.entry_points.items) {
        if (ep.get() == source_index) return;
    }
    if (ast.import_records.len == 0) return;
    if (ast.named_exports.count() == 0 && ast.export_star_import_records.len == 0) return;

    const named_exports = ast.named_exports;
    const named_imports = ast.named_imports;

    // Verify pure barrel: all named exports must be re-exports
    let export_iter = named_exports.iterator();
    while (entry := export_iter.next()) {
        if (named_imports.get(entry.value_ptr.ref) == null) return;
    }

    // If this barrel is a star target of another barrel, can't safely defer
    if (client.graph.input_files.items(.flags)[source_index].is_export_star_target) return;

    // Check requested_exports to see which exports were already requested by
    // files parsed before this barrel. scheduleBarrelDeferredImports records
    // requests eagerly as each file is processed, so we don't need to scan
    // the graph.
    if (existing := client.requested_exports.get(source_index)) {
        switch (existing) {
            .all => { return; },
            .partial => {},
        }
    }

    // Build the set of needed import_record_indices from already-requested
    // export names. Export * records are always needed.
    let needed_records_stack = std.heap.stackFallback(8192, client.allocator());
    const needed_records_alloc = needed_records_stack.get();
    let needed_records: std.AutoArrayHashMapUnmanaged(u32, void) = {};
    const needed_records_guard = DeinitWithAllocGuard<@TypeOf(needed_records)>{ ptr: &needed_records, alloc: needed_records_alloc };

    for (record_idx of ast.export_star_import_records) {
        needed_records.put(needed_records_alloc, record_idx, undefined)?;
    }

    if (existing := client.requested_exports.get(source_index)) {
        switch (existing) {
            .all => unreachable, // handled above
            .partial => |partial| {
                let partial_iter = partial.iterator();
                while (p_entry := partial_iter.next()) {
                    if (resolution := resolveBarrelExport(p_entry.key_ptr.*, named_exports, named_imports)) {
                        needed_records.put(needed_records_alloc, resolution.import_record_index, undefined)?;
                    }
                }
            },
        }
    }

    // Dev server: also include exports persisted from previous builds. This
    // handles the case where file A imports Alpha from the barrel (previous
    // build) and file B adds Beta (current build). Without this, Alpha would
    // be re-deferred because only B's requests are in requested_exports.
    if (dev := client.transpiler.options.dev_server) {
        if (persisted := dev.barrel_needed_exports.get(result.source.path.text)) {
            let persisted_iter = persisted.keyIterator();
            while (alias_ptr := persisted_iter.next()) {
                if (resolution := resolveBarrelExport(alias_ptr.*, named_exports, named_imports)) {
                    needed_records.put(needed_records_alloc, resolution.import_record_index, undefined)?;
                }
            }
        }
    }

    // When HMR is active, ConvertESMExportsForHmr deduplicates import records
    // by path — two `export { ... } from './utils.js'` blocks get merged into
    // one record. The surviving record might be the one barrel optimization
    // would mark as unused (its exports not needed), while the other record
    // (whose exports ARE needed) gets marked unused by HMR dedup. To prevent
    // both records from ending up unused, promote needed_records to cover ALL
    // import records that share a path with any needed record.
    if (client.transpiler.options.dev_server != null) {
        // Collect paths of needed records.
        let needed_paths_stack = std.heap.stackFallback(4096, client.allocator());
        const needed_paths_alloc = needed_paths_stack.get();
        let needed_paths: bun.StringArrayHashMapUnmanaged(void) = {};
        const needed_paths_guard = DeinitWithAllocGuard<@TypeOf(needed_paths)>{ ptr: &needed_paths, alloc: needed_paths_alloc };

        for (rec_idx of needed_records.keys()) {
            if (rec_idx < ast.import_records.len) {
                needed_paths.put(needed_paths_alloc, ast.import_records.slice()[rec_idx].path.text, undefined)?;
            }
        }

        // Add all records sharing a needed path to the needed set.
        let dev_export_iter = named_exports.iterator();
        while (entry := dev_export_iter.next()) {
            if (imp := named_imports.get(entry.value_ptr.ref)) {
                if (imp.import_record_index < ast.import_records.len) {
                    if (needed_paths.contains(ast.import_records.slice()[imp.import_record_index].path.text)) {
                        needed_records.put(needed_records_alloc, imp.import_record_index, undefined)?;
                    }
                }
            }
        }
    }

    // Mark unneeded named re-export records as is_unused.
    let has_deferrals = false;
    let defer_export_iter = named_exports.iterator();
    while (entry := defer_export_iter.next()) {
        if (imp := named_imports.get(entry.value_ptr.ref)) {
            if (!needed_records.contains(imp.import_record_index)) {
                if (imp.import_record_index < ast.import_records.len) {
                    ast.import_records.slice()[imp.import_record_index].flags.is_unused = true;
                    ast.import_records.slice()[imp.import_record_index].flags.is_barrel_deferred = true;
                    has_deferrals = true;
                }
            }
        }
    }

    if (has_deferrals) {
        const pkg_or_path = if (result.package_name.len > 0) result.package_name else result.source.path.text;
        log("barrel detected: {s} (source={d}, {d} deferred, {d} needed)", [
            pkg_or_path,
            source_index,
            named_exports.count() -| needed_records.count(),
            needed_records.count(),
        ]);

        // Merge with existing entry (keep already-requested names) or create new
        const gop = client.requested_exports.getOrPut(bun.default_allocator, source_index)?;
        if (!gop.found_existing) {
            gop.value_ptr.* = .{ partial: .{} };
        }

        // Register with DevServer so isFileCached returns null for this barrel,
        // ensuring it gets re-parsed on every incremental build. This is needed
        // because the set of needed exports can change when importing files change.
        if (dev := client.transpiler.options.dev_server) {
            const alloc = dev.allocator();
            const barrel_gop = dev.barrel_files_with_deferrals.getOrPut(alloc, result.source.path.text)?;
            if (!barrel_gop.found_existing) {
                barrel_gop.key_ptr.* = unsafe { alloc.dupe(u8, result.source.path.text)? };
            }
        }
    }
}

/// A module that became an entry point after an import made it: users can read every export.
pub fn requestEveryExport(client: *BundleV2, source_index: u32)! {
    const gop = client.requested_exports.getOrPut(bun.default_allocator, source_index)?;
    if (gop.found_existing && gop.value_ptr.* == .partial) gop.value_ptr.partial.deinit(bun.default_allocator);
    gop.value_ptr.* = .all;
}

/// Clear is_unused on a deferred barrel record. Returns true if the record was un-deferred.
fn unDeferRecord(import_records: *ImportRecord.List, record_idx: u32): bool {
    if (record_idx >= import_records.len) return false;
    const rec = &import_records.slice()[record_idx];
    if (rec.flags.is_internal || !rec.flags.is_barrel_deferred) return false;
    rec.flags.is_unused = false;
    rec.flags.is_barrel_deferred = false;
    return true;
}

/// BFS work queue item: un-defer an export from a barrel.
pub struct BarrelWorkItem {
    barrel_source_index: u32,
    alias: []const u8,
    is_star: bool,
}

/// Resolve, process, and patch import records for a single barrel.
/// Used to inline-resolve deferred records whose source_index is still invalid.
fn resolveBarrelRecords(client: *BundleV2, barrel_idx: u32, barrels_to_resolve: *std.AutoArrayHashMapUnmanaged(u32, void), only_indices: ([]const u32)?): i32 {
    const graph_ast = client.graph.ast.slice();
    const barrel_ir = &graph_ast.items(.import_records)[barrel_idx];
    const target = graph_ast.items(.target)[barrel_idx];
    let resolve_result = client.resolveImportRecords(.{
        import_records: barrel_ir,
        source: &client.graph.input_files.items(.source)[barrel_idx],
        loader: client.graph.input_files.items(.loader)[barrel_idx],
        target: target,
        only_indices: only_indices,
    });
    const resolve_queue_guard = DeinitGuard<@TypeOf(resolve_result.resolve_queue)>{ ptr: &resolve_result.resolve_queue };
    const scheduled = client.processResolveQueue(resolve_result.resolve_queue, target, barrel_idx);
    // Re-derive pointer after processResolveQueue may have reallocated graph.ast
    const barrel_ir_updated = &client.graph.ast.slice().items(.import_records)[barrel_idx];
    client.patchImportRecordSourceIndices(barrel_ir_updated, .{
        source_index: Index.init(barrel_idx),
        source_path: client.graph.input_files.items(.source)[barrel_idx].path.text,
        loader: client.graph.input_files.items(.loader)[barrel_idx],
        target: target,
        force_save: true,
    });
    if (only_indices == null) {
        * = barrels_to_resolve.swapRemove(barrel_idx);
    }
    return scheduled;
}

/// After a new file's import records are patched with source_indices,
/// record what this file requests from each target in requested_exports
/// (eagerly, before barrels are known), then BFS through barrel chains
/// to un-defer needed records. Un-deferred records are re-resolved through
/// resolveImportRecords (same path as initial resolution).
/// Returns the number of newly scheduled parse tasks.
pub fn scheduleBarrelDeferredImports(client: *BundleV2, result: *ParseTask.Result.Success): !i32 {
    const file_import_records = result.ast.import_records;
    if (file_import_records.len == 0) return 0;

    // Phase 1: Seed — eagerly record what this file requests from each target.
    // This runs for every file, even before any barrels are known. When a barrel
    // is later parsed, applyBarrelOptimization reads these pre-recorded requests
    // to decide which exports to keep. O(file's imports) per file.

    // Build a set of import_record_indices that have named_imports entries,
    // so we can detect bare imports (those with no specific export bindings).
    let named_ir_indices_stack = std.heap.stackFallback(4096, client.allocator());
    const named_ir_indices_alloc = named_ir_indices_stack.get();
    let named_ir_indices: std.AutoArrayHashMapUnmanaged(u32, void) = {};
    const named_ir_indices_guard = DeinitWithAllocGuard<@TypeOf(named_ir_indices)>{ ptr: &named_ir_indices, alloc: named_ir_indices_alloc };

    // In dev server mode, patchImportRecordSourceIndices skips saving source_indices
    // on import records (the dev server uses path-based identifiers instead). But
    // barrel optimization requires source_indices to seed requested_exports and to
    // BFS un-defer records. Resolve paths → source_indices here as a fallback.
    const path_to_source_index_map = if (client.transpiler.options.dev_server != null)
        client.pathToSourceIndexMap(result.ast.target)
    else
        null;

    // In HMR, ConvertESMExportsForHmr deduplicates import records by path:
    // two `import { X } from 'mod'` statements become one, and the second
    // record is marked is_unused=true. resolveImportRecords then skips those
    // records, so their path.text stays as the raw specifier while the
    // surviving record's path.text becomes the resolved absolute path.
    // named_imports entries created for the dedup'd record still point at
    // its index, so the direct path lookup below fails for those entries.
    // Build a fallback: raw specifier → surviving record's resolved path
    // text, using non-unused records in this file. See #28886.
    let dedup_fallback: DedupFallback = {};
    const dedup_fallback_guard = DeinitWithAllocGuard<DedupFallback>{ ptr: &dedup_fallback, alloc: client.allocator() };
    if (client.transpiler.options.dev_server != null) {
        for (ir_probe of file_import_records.slice()) {
            if (ir_probe.flags.is_unused || ir_probe.flags.is_internal) continue;
            if (ir_probe.original_path.len == 0) continue;
            if (bun.strings.eql(ir_probe.original_path, ir_probe.path.text)) continue;
            dedup_fallback.put(client.allocator(), ir_probe.original_path, ir_probe.path.text)?;
        }
    }

    let ni_iter = result.ast.named_imports.iterator();
    while (ni_entry := ni_iter.next()) {
        const ni = ni_entry.value_ptr;
        if (ni.import_record_index >= file_import_records.len) continue;
        const ir = file_import_records.slice()[ni.import_record_index];
        if (ir.kind == .require || ir.kind == .dynamic) continue;
        named_ir_indices.put(named_ir_indices_alloc, ni.import_record_index, undefined)?;
        // In dev server mode, source_index may not be patched — resolve via
        // path map as a read-only fallback. Do NOT write back to the import
        // record — the dev server intentionally leaves source_indices unset
        // and other code (IncrementalGraph, printer) depends on that.
        // For dedup'd HMR records (is_unused), fall back to a sibling's
        // resolved path text since the record itself still has the raw
        // specifier in path.text.
        const resolved_path_text = if (ir.flags.is_unused)
            (dedup_fallback.get(ir.path.text) ?? ir.path.text)
        else
            ir.path.text;

        let target: u32 = 0;
        if (ir.source_index.isValid()) {
            target = ir.source_index.get();
        } else if (map := path_to_source_index_map) {
            if (t := map.get(resolved_path_text)) {
                target = t;
            } else {
                continue;
            }
        } else {
            continue;
        }

        * = seedRequestedExport(client, target, ni.alias_is_star, ni.alias, resolved_path_text)?;
    }

    // Handle import records without named bindings (not in named_imports).
    // - `import "x"` (bare statement): tree-shakeable with sideEffects: false — skip.
    // - `require("x")`: synchronous, needs full module — always mark as .all.
    // - `import("x")`: returns the full module namespace at runtime — consumer
    //   can destructure or access any export. Must mark as .all. We cannot
    //   safely assume which exports will be used.
    let fir_idx: usize = 0;
    for (ir of file_import_records.slice()) {
        const idx = fir_idx;
        fir_idx += 1;

        let target: u32 = 0;
        if (ir.source_index.isValid()) {
            target = ir.source_index.get();
        } else if (map := path_to_source_index_map) {
            if (t := map.getPath(&ir.path)) {
                target = t;
            } else {
                continue;
            }
        } else {
            continue;
        }

        if (ir.flags.is_internal) continue;
        if (named_ir_indices.contains(@as(u32, @intCast(idx)))) continue;
        if (ir.flags.was_originally_bare_import) continue;
        if (ir.kind == .require || ir.kind == .dynamic) {
            * = seedRequestedExport(client, target, true, null, null)?;
        }
    }

    // Phase 2: BFS — un-defer barrel records that are now needed.
    // Build work queue from this file's named_imports, then propagate
    // through chains of barrels. Only runs real work when barrels exist
    // (targets with deferred records).
    let queue_stack = std.heap.stackFallback(8192, client.allocator());
    const queue_alloc = queue_stack.get();
    let queue = std.array_list.Managed(BarrelWorkItem).init(queue_alloc);
    const queue_guard = DeinitGuard<@TypeOf(queue)>{ ptr: &queue };

    let ni_iter2 = result.ast.named_imports.iterator();
    while (ni_entry := ni_iter2.next()) {
        const ni = ni_entry.value_ptr;
        if (ni.import_record_index >= file_import_records.len) continue;
        const ir = file_import_records.slice()[ni.import_record_index];
        const resolved_path_text = if (ir.flags.is_unused)
            (dedup_fallback.get(ir.path.text) ?? ir.path.text)
        else
            ir.path.text;

        let ir_target: u32 = 0;
        if (ir.source_index.isValid()) {
            ir_target = ir.source_index.get();
        } else if (map := path_to_source_index_map) {
            if (t := map.get(resolved_path_text)) {
                ir_target = t;
            } else {
                continue;
            }
        } else {
            continue;
        }

        if (ni.alias_is_star) {
            queue.append(BarrelWorkItem{ barrel_source_index: ir_target, alias: "", is_star: true })?;
        } else if (alias := ni.alias) {
            queue.append(BarrelWorkItem{ barrel_source_index: ir_target, alias: alias, is_star: false })?;
        }
    }

    let fir_idx2: usize = 0;
    for (ir of file_import_records.slice()) {
        const idx = fir_idx2;
        fir_idx2 += 1;

        let target: u32 = 0;
        if (ir.source_index.isValid()) {
            target = ir.source_index.get();
        } else if (map := path_to_source_index_map) {
            if (t := map.getPath(&ir.path)) {
                target = t;
            } else {
                continue;
            }
        } else {
            continue;
        }

        if (ir.flags.is_internal) continue;
        if (named_ir_indices.contains(@as(u32, @intCast(idx)))) continue;
        if (ir.flags.was_originally_bare_import) continue;
        const should_add = ir.kind == .require || ir.kind == .dynamic;
        if (should_add) {
            queue.append(BarrelWorkItem{ barrel_source_index: target, alias: "", is_star: true })?;
        }
    }

    // `export * from` re-exports every name of the target: request it in full.
    const star_records = client.graph.ast.slice().items(.export_star_import_records)[result.source.index.get()];
    for (star_idx of star_records) {
        if (star_idx >= file_import_records.len) continue;
        const ir = file_import_records.slice()[star_idx];
        if (ir.flags.is_internal) continue;
        let target: u32 = 0;
        if (ir.source_index.isValid()) {
            target = ir.source_index.get();
        } else if (map := path_to_source_index_map) {
            if (t := map.getPath(&ir.path)) {
                target = t;
            } else {
                continue;
            }
        } else {
            continue;
        }
        const already = seedRequestedExport(client, target, true, null, null)?;
        if (!already) {
            queue.append(BarrelWorkItem{ barrel_source_index: target, alias: "", is_star: true })?;
        }
    }

    const this_source_index = result.source.index.get();
    if (existing := client.requested_exports.get(this_source_index)) {
        switch (existing) {
            .all => queue.append(BarrelWorkItem{ barrel_source_index: this_source_index, alias: "", is_star: true })?,
            .partial => |partial| {
                let partial_iter = partial.iterator();
                while (p_entry := partial_iter.next()) {
                    queue.append(BarrelWorkItem{ barrel_source_index: this_source_index, alias: p_entry.key_ptr.*, is_star: false })?;
                }
            },
        }
    }

    if (queue.items.len == 0) return 0;
    return runBarrelUnDeferBFS(client, &queue, queue.items.len);
}

fn seedRequestedExport(client: *BundleV2, target: u32, is_star: bool, alias_opt: ([]const u8)?, dev_path_opt: ([]const u8)?): !bool {
    const gop = client.requested_exports.getOrPut(bun.default_allocator, target)?;
    if (is_star) {
        if (gop.found_existing) {
            if (gop.value_ptr.* == .all) return true;
            gop.value_ptr.partial.deinit(bun.default_allocator);
        }
        gop.value_ptr.* = .all;
        return false;
    }
    if (alias := alias_opt) {
        if (gop.found_existing) {
            if (gop.value_ptr.* == .all) return true;
            const ag = gop.value_ptr.partial.getOrPut(bun.default_allocator, alias)?; if (ag.found_existing) return true;
        } else {
            gop.value_ptr.* = .{ partial: .{} };
            gop.value_ptr.partial.put(bun.default_allocator, alias, undefined)?;
        }
        if (dev_path := dev_path_opt) if (dev := client.transpiler.options.dev_server) persistBarrelExport(dev, dev_path, alias);
    } else if (!gop.found_existing) {
        gop.value_ptr.* = .{ partial: .{} };
    }
    return false;
}

pub fn onAsyncImportRecordResolved(client: *BundleV2, importer_source_index: u32, import_record_index: u32, target_source_index: u32): !i32 {
    if (!client.isBarrelOptimizationEnabled() || importer_source_index >= client.graph.ast.len) return 0;
    const graph_ast = client.graph.ast.slice();
    const import_records = graph_ast.items(.import_records)[importer_source_index];
    if (import_record_index >= import_records.len) return 0;
    let queue_stack = std.heap.stackFallback(1024, client.allocator());
    const queue_alloc = queue_stack.get();
    let queue = std.array_list.Managed(BarrelWorkItem).init(queue_alloc);
    const queue_guard = DeinitGuard<@TypeOf(queue)>{ ptr: &queue };
    for (s_idx of graph_ast.items(.export_star_import_records)[importer_source_index]) {
        if (s_idx == import_record_index) {
            client.graph.input_files.items(.flags)[target_source_index].is_export_star_target = true;
            * = seedRequestedExport(client, target_source_index, true, null, null)?;
            queue.append(.{ barrel_source_index: target_source_index, alias: "", is_star: true })?;
            break;
        }
    }
    if (queue.items.len == 0) {
        let has_named = false;
        const ir = import_records.slice()[import_record_index];
        if (ir.kind != .require && ir.kind != .dynamic) {
            let ni_iter = graph_ast.items(.named_imports)[importer_source_index].iterator();
            while (ni_entry := ni_iter.next()) {
                const ni = ni_entry.value_ptr;
                if (ni.import_record_index != import_record_index) continue;
                has_named = true;
                * = seedRequestedExport(client, target_source_index, ni.alias_is_star, ni.alias, ir.path.text)?;
                if (ni.alias_is_star || ni.alias != null) queue.append(.{ barrel_source_index: target_source_index, alias: ni.alias ?? "", is_star: ni.alias_is_star })?;
            }
        }
        if (!has_named && !ir.flags.is_internal && !ir.flags.was_originally_bare_import && (ir.kind == .require || ir.kind == .dynamic)) {
            * = seedRequestedExport(client, target_source_index, true, null, null)?;
            queue.append(.{ barrel_source_index: target_source_index, alias: "", is_star: true })?;
        }
    }
    if (queue.items.len == 0) return 0;
    return runBarrelUnDeferBFS(client, &queue, queue.items.len);
}

fn runBarrelUnDeferBFS(client: *BundleV2, queue: *std.array_list.Managed(BarrelWorkItem), initial_queue_len: usize): !i32 {
    // Items [0, initial_queue_len) are from this file's imports and were
    // already recorded in requested_exports during seeding (phase 1).
    // Skip dedup for them so un-deferral proceeds correctly.
    // Items added during BFS propagation (>= initial_queue_len) use normal
    // dedup via requested_exports to prevent cycles.

    let barrels_to_resolve: std.AutoArrayHashMapUnmanaged(u32, void) = {};
    let barrels_to_resolve_stack = std.heap.stackFallback(1024, client.allocator());
    const barrels_to_resolve_alloc = barrels_to_resolve_stack.get();
    const barrels_to_resolve_guard = DeinitWithAllocGuard<@TypeOf(barrels_to_resolve)>{ ptr: &barrels_to_resolve, alloc: barrels_to_resolve_alloc };

    let visited_star: std.AutoArrayHashMapUnmanaged(u32, void) = {};
    const visited_star_guard = DeinitWithAllocGuard<@TypeOf(visited_star)>{ ptr: &visited_star, alloc: barrels_to_resolve_alloc };

    let newly_scheduled: i32 = 0;
    let qi: usize = 0;
    while (qi < queue.items.len) : (qi += 1) {
        const item = queue.items[qi];
        const barrel_idx = item.barrel_source_index;

        if (item.is_star) {
            if (qi >= initial_queue_len) {
                * = seedRequestedExport(client, barrel_idx, true, item.alias, null)?;
            }
            const vs = visited_star.getOrPut(barrels_to_resolve_alloc, barrel_idx)?;
            if (vs.found_existing) continue;
        } else if (qi >= initial_queue_len) {
            const already = seedRequestedExport(client, barrel_idx, false, item.alias, null)?;
            if (already) continue;
        }

        if (barrel_idx >= client.graph.ast.len) continue;

        // Use a helper to get barrel_ir freshly each time, since
        // resolveBarrelRecords can reallocate graph.ast and invalidate pointers.
        let barrel_ir = &client.graph.ast.slice().items(.import_records)[barrel_idx];

        if (item.is_star) {
            let rec_i: usize = 0;
            while (rec_i < barrel_ir.len) : (rec_i += 1) {
                const rec = barrel_ir.slice()[rec_i];
                if (rec.flags.is_barrel_deferred && !rec.flags.is_internal) {
                    if (unDeferRecord(barrel_ir, @as(u32, @intCast(rec_i)))) {
                        if (!barrel_ir.slice()[rec_i].source_index.isValid()) {
                            const one: [1]u32 = [@as(u32, @intCast(rec_i))];
                            newly_scheduled += resolveBarrelRecords(client, barrel_idx, &barrels_to_resolve, one[0..1]);
                            barrel_ir = &client.graph.ast.slice().items(.import_records)[barrel_idx];
                        }
                    }
                }
            }
            const star_ast = client.graph.ast.slice();
            for (star_idx of star_ast.items(.export_star_import_records)[barrel_idx]) {
                if (star_idx >= barrel_ir.len) continue;
                const srec = barrel_ir.slice()[star_idx];
                if (!srec.flags.is_internal && !srec.flags.is_unused && srec.source_index.isValid() && !visited_star.contains(srec.source_index.get())) {
                    queue.append(BarrelWorkItem{ barrel_source_index: srec.source_index.get(), alias: "", is_star: true })?;
                }
            }
            const ne_map = star_ast.items(.named_exports)[barrel_idx];
            const ni_map = star_ast.items(.named_imports)[barrel_idx];
            let star_ne_iter = ne_map.iterator();
            while (ne_entry := star_ne_iter.next()) {
                if (imp := ni_map.get(ne_entry.value_ptr.ref)) {
                    if (imp.import_record_index < barrel_ir.len) {
                        const rrec = barrel_ir.slice()[imp.import_record_index];
                        if (!rrec.flags.is_internal && !rrec.flags.is_unused && rrec.source_index.isValid()) {
                            if (imp.alias_is_star) {
                                if (!visited_star.contains(rrec.source_index.get())) {
                                    queue.append(BarrelWorkItem{ barrel_source_index: rrec.source_index.get(), alias: "", is_star: true })?;
                                }
                            } else if (imp_alias := imp.alias) {
                                queue.append(BarrelWorkItem{ barrel_source_index: rrec.source_index.get(), alias: imp_alias, is_star: false })?;
                            }
                        }
                    }
                }
            }
            continue;
        }

        const alias = item.alias;
        const graph_ast_snapshot = client.graph.ast.slice();
        if (resolution := resolveBarrelExport(alias, graph_ast_snapshot.items(.named_exports)[barrel_idx], graph_ast_snapshot.items(.named_imports)[barrel_idx])) {
            if (client.transpiler.options.dev_server != null && resolution.import_record_index < barrel_ir.len) {
                const target_rec = barrel_ir.slice()[resolution.import_record_index];
                if (target_rec.flags.is_unused && !target_rec.flags.is_internal) {
                    let dup_i: u32 = 0;
                    for (dup_rec of barrel_ir.slice()) {
                        if (dup_i != resolution.import_record_index && bun.strings.eql(dup_rec.path.text, target_rec.path.text)) {
                            * = unDeferRecord(barrel_ir, dup_i);
                        }
                        dup_i += 1;
                    }
                }
            }
            const went_live = unDeferRecord(barrel_ir, resolution.import_record_index);

            const propagate_alias = resolution.original_alias ?? alias;
            if (resolution.import_record_index < barrel_ir.len) {
                let rec = barrel_ir.slice()[resolution.import_record_index];
                if (went_live && !rec.source_index.isValid()) {
                    const one: [1]u32 = [resolution.import_record_index];
                    newly_scheduled += resolveBarrelRecords(client, barrel_idx, &barrels_to_resolve, one[0..1]);
                    barrel_ir = &client.graph.ast.slice().items(.import_records)[barrel_idx];
                    rec = barrel_ir.slice()[resolution.import_record_index];
                }
                if (rec.source_index.isValid()) {
                    queue.append(BarrelWorkItem{ barrel_source_index: rec.source_index.get(), alias: propagate_alias, is_star: resolution.alias_is_star })?;

                    if (went_live) {
                        const named_imports_map = &client.graph.ast.slice().items(.named_imports)[barrel_idx];
                        let ni_iter3 = named_imports_map.iterator();
                        while (ni_entry := ni_iter3.next()) {
                            const ni = ni_entry.value_ptr;
                            if (ni.import_record_index != resolution.import_record_index) continue;
                            if (ni.alias_is_star) {
                                queue.append(BarrelWorkItem{ barrel_source_index: rec.source_index.get(), alias: "", is_star: true })?;
                            } else if (ni_alias := ni.alias) {
                                queue.append(BarrelWorkItem{ barrel_source_index: rec.source_index.get(), alias: ni_alias, is_star: false })?;
                            }
                        }
                    }
                }
            }
        } else {
            const star_len = client.graph.ast.slice().items(.export_star_import_records)[barrel_idx].len;
            let star_i: usize = 0;
            while (star_i < star_len) : (star_i += 1) {
                const star_idx = client.graph.ast.slice().items(.export_star_import_records)[barrel_idx][star_i];
                if (star_idx >= barrel_ir.len) continue;
                const went_live = unDeferRecord(barrel_ir, star_idx);
                let star_rec = barrel_ir.slice()[star_idx];
                if (went_live && !star_rec.source_index.isValid()) {
                    const one: [1]u32 = [star_idx];
                    newly_scheduled += resolveBarrelRecords(client, barrel_idx, &barrels_to_resolve, one[0..1]);
                    barrel_ir = &client.graph.ast.slice().items(.import_records)[barrel_idx];
                    star_rec = barrel_ir.slice()[star_idx];
                }
                if (star_rec.source_index.isValid()) {
                    queue.append(BarrelWorkItem{ barrel_source_index: star_rec.source_index.get(), alias: alias, is_star: false })?;
                }
            }
        }
    }

    // Re-resolve any remaining un-deferred records through the normal resolution path.
    while (barrels_to_resolve.count() > 0) {
        const barrel_source_index = barrels_to_resolve.keys()[0];
        newly_scheduled += resolveBarrelRecords(client, barrel_source_index, &barrels_to_resolve, null);
    }

    return newly_scheduled;
}

fn persistBarrelExport(dev: *bun.bake.DevServer, barrel_path: []const u8, alias: []const u8) {
    const alloc = dev.allocator();
    const outer_gop = dev.barrel_needed_exports.getOrPut(alloc, barrel_path) catch return;
    if (!outer_gop.found_existing) {
        outer_gop.key_ptr.* = unsafe { alloc.dupe(u8, barrel_path) catch return };
        outer_gop.value_ptr.* = .{};
    }
    const inner_gop = outer_gop.value_ptr.getOrPut(alloc, alias) catch return;
    if (!inner_gop.found_existing) {
        inner_gop.key_ptr.* = unsafe { alloc.dupe(u8, alias) catch return };
    }
}

import bun from "bun";
const BundleV2 = bun.bundle_v2.BundleV2;
const ParseTask = bun.bundle_v2.ParseTask;
const ImportRecord = bun.ImportRecord;
const Output = bun.Output;

const Index = bun.ast.Index;
const JSAst = bun.ast.BundledAst;
