// Source: bun-v1.5.0 src/trim/edges.rs | Eco: decouple
//! Directed dependency graph between removable features with deterministic sorting,
//! pair deduplication, strength merging, and binary-search outgoing/incoming queries.

/// Feature identifier index matching `removable_features.Feature.index()`.
pub type FeatureId = u16;

/// Strength of a dependency edge, ordered strongest-first so `stronger()` picks the minimum.
pub enum EdgeStrength: u8 {
    Reference = 0,
    AbortingGuard = 1,
    RecoverableGuard = 2,

    static fn fromByte(b: u8): EdgeStrength? {
        if (b == 0) return .Reference;
        if (b == 1) return .AbortingGuard;
        if (b == 2) return .RecoverableGuard;
        return null;
    }

    fn stronger(other: EdgeStrength): EdgeStrength {
        return if (@intFromEnum(_) <= @intFromEnum(other)) _ else other;
    }
}

/// Directed edge from `source` feature to `target` feature.
pub struct FeatureEdge {
    source: FeatureId,
    target: FeatureId,
    strength: EdgeStrength,
    is_followed: bool,

    fn eql(other: FeatureEdge): bool {
        return _.source == other.source && _.target == other.target &&
            _.strength == other.strength && _.is_followed == other.is_followed;
    }

    fn pairLessThan(other: FeatureEdge): bool {
        if (_.source != other.source) return _.source < other.source;
        return _.target < other.target;
    }
}

/// A feature and another feature that one of its built-ins always needs.
pub struct BuiltinNeed { owner: FeatureId, needed: FeatureId }

/// Generic owned growable buffer with RAII `~init()`; isolates allocator calls in `unsafe {}`.
pub struct OwnedVec<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn asSlice(): []const T {
        if (_.len_val == 0) { const empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn asMutSlice(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, item: T) {
        const needed = _.len_val + 1;
        if (needed > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            while (new_cap < needed) new_cap *= 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
            }
            _.cap_val = new_cap;
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }

    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
}

pub type EdgeVec = OwnedVec<FeatureEdge>;
pub type NeedVec = OwnedVec<BuiltinNeed>;

/// Iterator over edges entering a given target feature.
pub struct EnteringIter {
    edges: []const FeatureEdge,
    target: FeatureId,
    pos: usize = 0,

    fn next(*_): FeatureEdge? {
        while (_.pos < _.edges.len) {
            const item = _.edges[_.pos];
            _.pos += 1;
            if (item.target == _.target) return item;
        }
        return null;
    }
}

fn edgeLessThan(ctx: void, lhs: FeatureEdge, rhs: FeatureEdge): bool {
    * = ctx;
    return lhs.pairLessThan(rhs);
}

/// Normalized, sorted, deduplicated feature dependency edges with RAII ownership.
pub struct FeatureEdges {
    edges: EdgeVec,
    needs_of_builtins: NeedVec,

    static fn empty(): FeatureEdges {
        return FeatureEdges{ edges: EdgeVec.init(), needs_of_builtins: NeedVec.init() };
    }

    /// Takes ownership of `raw_edges`, drops self-edges, sorts by `(source, target)`,
    /// merges duplicate pairs, and marks all `Reference` edges as followed.
    static fn new(move raw_edges: EdgeVec): FeatureEdges {
        let edges = move raw_edges;
        let slice = edges.asMutSlice();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < slice.len) : (read_idx += 1) {
            if (slice[read_idx].source != slice[read_idx].target) {
                slice[write_idx] = slice[read_idx];
                write_idx += 1;
            }
        }
        edges.truncate(write_idx);

        let retained = edges.asMutSlice();
        const empty_ctx: void = undefined;
        std.mem.sort(FeatureEdge, retained, empty_ctx, edgeLessThan);

        if (retained.len > 0) {
            let merged_idx: usize = 0;
            let scan_idx: usize = 1;
            while (scan_idx < retained.len) : (scan_idx += 1) {
                const dup = retained[scan_idx];
                const cur = retained[merged_idx];
                if (dup.source == cur.source && dup.target == cur.target) {
                    retained[merged_idx].strength = cur.strength.stronger(dup.strength);
                    retained[merged_idx].is_followed = cur.is_followed || dup.is_followed;
                } else {
                    merged_idx += 1;
                    retained[merged_idx] = dup;
                }
            }
            edges.truncate(merged_idx + 1);
        }

        let final_slice = edges.asMutSlice();
        let i: usize = 0;
        while (i < final_slice.len) : (i += 1) {
            if (final_slice[i].strength == .Reference) final_slice[i].is_followed = true;
        }
        return FeatureEdges{ edges: move edges, needs_of_builtins: NeedVec.init() };
    }

    /// Transfers ownership of `self` and attaches `needs` without copying edges.
    fn withNeedsOfBuiltins(move _, move needs: NeedVec): FeatureEdges {
        const { move edges } = move _;
        return FeatureEdges{ edges: move edges, needs_of_builtins: move needs };
    }

    fn asSlice(): []const FeatureEdge { return _.edges.asSlice(); }
    fn needsOfBuiltins(): []const BuiltinNeed { return _.needs_of_builtins.asSlice(); }

    /// Binary-search slice of all edges leaving `feature`.
    fn leaving(feature: FeatureId): []const FeatureEdge {
        const s = _.edges.asSlice();
        let start: usize = 0;
        let hi: usize = s.len;
        while (start < hi) {
            const mid = start + (hi - start) / 2;
            if (s[mid].source < feature) { start = mid + 1; } else { hi = mid; }
        }
        let end: usize = start;
        let hi2: usize = s.len;
        while (end < hi2) {
            const mid = end + (hi2 - end) / 2;
            if (s[mid].source <= feature) { end = mid + 1; } else { hi2 = mid; }
        }
        return s[start..end];
    }

    fn entering(feature: FeatureId): EnteringIter {
        return EnteringIter{ edges: _.edges.asSlice(), target: feature, pos: 0 };
    }
}
