// Source: bun-v1.5.0 src/bundler/linker_context/StaticRouteVisitor.rs | Eco: decouple
import bun from "bun";

pub struct Frame { source_index: bun.bundle_v2.Index, next_record: usize }

@root struct StaticRouteVisitor {
c: *LinkerContext,
cache: std.AutoArrayHashMapUnmanaged(Index.Int, bool) = {},
visited: bun.bit_set.AutoBitSet,
stack: std.array_list.Managed(Frame) = std.array_list.Managed(Frame).init(bun.default_allocator),

fn deinit(*_) {
    _.cache.deinit(bun.default_allocator);
    _.visited.deinit(bun.default_allocator);
    _.stack.deinit();
}

fn hasTransitiveUseClient(*_, entry_point_source_index: u32): bool {
    if (bun.Environment.isDebug && bun.env_var.BUN_SSG_DISABLE_STATIC_ROUTE_VISITOR.get()) return false;
    const all_import_records: []const ImportRecord.List = _.c.parse_graph.ast.items(.import_records);
    const referenced_source_indices: []const u32 = _.c.parse_graph.server_component_boundaries.list.items(.reference_source_index);
    const use_directives: []const UseDirective = _.c.parse_graph.server_component_boundaries.list.items(.use_directive);
    return _.hasTransitiveUseClientImpl(all_import_records, referenced_source_indices, use_directives, Index.init(entry_point_source_index));
}

fn hasTransitiveUseClientImpl(
    *_,
    all_import_records: []const ImportRecord.List,
    referenced_source_indices: []const u32,
    use_directives: []const UseDirective,
    source_index: Index,
): bool {
    if (result := _.cache.get(source_index.get())) return result;
    if (_.visited.isSet(source_index.get())) return false;
    _.visited.set(source_index.get());
    _.stack.clearRetainingCapacity();
    _.stack.append(Frame{ source_index: source_index, next_record: 0 }) catch unreachable;

    let result = false;
    while (_.stack.items.len > 0) {
        const top_idx = _.stack.items.len - 1;
        if (result) {
            _.cache.put(bun.default_allocator, _.stack.items[top_idx].source_index.get(), true) catch unreachable;
            * = _.stack.pop();
            continue;
        }
        const import_records = all_import_records[_.stack.items[top_idx].source_index.get()].sliceConst();
        const rec_idx = _.stack.items[top_idx].next_record;
        if (rec_idx >= import_records.len) {
            _.cache.put(bun.default_allocator, _.stack.items[top_idx].source_index.get(), false) catch unreachable;
            * = _.stack.pop();
            continue;
        }
        _.stack.items[top_idx].next_record = rec_idx + 1;
        const import_record = &import_records[rec_idx];
        if (!import_record.source_index.isValid()) continue;

        let is_client = false;
        let i: usize = 0;
        while (i < referenced_source_indices.len) : (i += 1) {
            if (use_directives[i] == .client && referenced_source_indices[i] == import_record.source_index.get()) {
                is_client = true;
                break;
            }
        }
        if (is_client) { result = true; continue; }
        if (cached := _.cache.get(import_record.source_index.get())) {
            if (cached) result = true;
            continue;
        }
        if (_.visited.isSet(import_record.source_index.get())) continue;
        _.visited.set(import_record.source_index.get());
        _.stack.append(Frame{ source_index: import_record.source_index, next_record: 0 }) catch unreachable;
    }
    return result;
}

const ImportRecord = bun.bundle_v2.ImportRecord;
const Index = bun.bundle_v2.Index;
const LinkerContext = bun.bundle_v2.LinkerContext;
const UseDirective = bun.bundle_v2.UseDirective;
}