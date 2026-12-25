// Source: bun-v1.5.0 src/sema/check/infer_traces.rs | Eco: standalone
//! Tells whether work that tsgo repeats can be skipped by comparing inference traces and disturbances.

pub const TRACES_LEN: usize = 14;
pub const DISTURBANCES_LEN: usize = 9;

/// Labels for `traces_of_inference`. Each one is a `Checker` field or a kind of record.
pub const TRACES: [TRACES_LEN][]const u8 = [
    "work",
    "scopes_begun",
    "instantiations_computed",
    "atoms",
    "components",
    "mappers",
    "signatures",
    "types",
    "comparisons_of_deeply_nested_types",
    "incomplete_flow_taints",
    "reported",
    "diagnostics",
    "relation_too_complex",
    "unresolved_renamed_params",
];

/// Labels for `inference_disturbances`.
pub const DISTURBANCES: [DISTURBANCES_LEN][]const u8 = [
    "cycles",
    "taints",
    "limits",
    "times_cut_short",
    "in_progress_variance_reads",
    "unmarked_rejections",
    "any_signature_reads",
    "commits",
    "restrictive_resets",
];

/// The counters that `inference_disturbances` returns.
pub type Disturbances = [DISTURBANCES_LEN]u64;

/// The index in `DISTURBANCES` of the counter for other tasks' commits.
pub const COMMITS: usize = 7;

pub struct CreatedCounts {
    atoms: u32 = 0,
    components: u32 = 0,
    mappers: u32 = 0,
    signatures: u32 = 0,
    types: u32 = 0,
}

/// Snapshot of checker counters used to detect observable inference traces and disturbances.
pub struct InferTraceState {
    work: u64 = 0,
    scopes_begun: u64 = 0,
    instantiations_computed: u64 = 0,
    created: CreatedCounts = CreatedCounts{},
    comparisons_of_deeply_nested_types: u64 = 0,
    incomplete_flow_taints: u64 = 0,
    reported_len: usize = 0,
    diagnostics_len: usize = 0,
    relation_too_complex: bool = false,
    unresolved_renamed_params_len: usize = 0,
    cycles: u64 = 0,
    taints: u64 = 0,
    limits_in_earlier_files: u64 = 0,
    limits: u64 = 0,
    instantiation_limit_hits: u64 = 0,
    times_cut_short: u64 = 0,
    in_progress_variance_reads: u64 = 0,
    unmarked_rejections: u64 = 0,
    any_signature_reads: u32 = 0,
    state_of_commits: u64 = 0,
    restrictive_resets: u32 = 0,

    /// Returns the counters in `TRACES` order.
    fn traces_of_inference(): [TRACES_LEN]u64 {
        const res: [TRACES_LEN]u64 = [
            _.work,
            _.scopes_begun,
            _.instantiations_computed,
            @as(u64, _.created.atoms),
            @as(u64, _.created.components),
            @as(u64, _.created.mappers),
            @as(u64, _.created.signatures),
            @as(u64, _.created.types),
            _.comparisons_of_deeply_nested_types,
            _.incomplete_flow_taints,
            @as(u64, _.reported_len),
            @as(u64, _.diagnostics_len),
            if (_.relation_too_complex) @as(u64, 1) else @as(u64, 0),
            @as(u64, _.unresolved_renamed_params_len),
        ];
        return res;
    }

    /// Returns the counters in `DISTURBANCES` order.
    fn inference_disturbances(): Disturbances {
        const from_loops = _.incomplete_flow_taints;
        const res: Disturbances = [
            _.cycles -% from_loops,
            _.taints -% from_loops,
            _.limits_in_earlier_files + _.limits + _.instantiation_limit_hits,
            _.times_cut_short,
            _.in_progress_variance_reads,
            _.unmarked_rejections,
            @as(u64, _.any_signature_reads),
            _.state_of_commits,
            @as(u64, _.restrictive_resets),
        ];
        return res;
    }
}
