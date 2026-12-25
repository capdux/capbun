// Source: bun-v1.5.0 src/sema/check/shared_indexes.rs | Eco: standalone
//! Per-file shared checker indexes (`SharedIndexes`) and sharing lifecycle helpers.

pub type Atom = u32;
pub type SymbolId = u32;
pub type ClassId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type FileId = u32;
pub type TypeId = u32;

/// Number of lazily-populated index slots on `SharedIndexes`.
pub const SHARED_INDEXES_COUNT: usize = 7;

/// Reference from a binding symbol to an expression site.
pub struct SymbolExprRef {
    symbol: SymbolId = 0,
    expr: ExprId = 0,
}

/// Reference from a function to a `this` expression site.
pub struct FnExprRef {
    func: FnId = 0,
    expr: ExprId = 0,
}

/// Pair of an AOT subject identifier and its inferred `TypeId`.
pub struct SubjectTypeEntry {
    subject_tag: u8 = 0,
    subject_id: u32 = 0,
    type_id: TypeId = 0,
}

/// Write-once cell mirroring `std::sync::OnceLock<*!?>`.
pub struct OncePtr {
    value: *!? = null,
    initialized: bool = false,

    fn isSet(): bool {
        return _.initialized;
    }

    fn get(): *!? {
        if (!_.initialized) return null;
        return _.value;
    }

    /// Sets the cell if uninitialized. Returns true if the value was stored.
    fn set(*_, val: *!?): bool {
        if (_.initialized) return false;
        _.value = val;
        _.initialized = true;
        return true;
    }

    /// Returns the stored value, initializing it via `create_fn` on first access.
    fn getOrInit(*_, ctx: *!?, create_fn: CreatePtrFn): *!? {
        if (!_.initialized) {
            _.value = create_fn(ctx);
            _.initialized = true;
        }
        return _.value;
    }
}

pub type OpaqueOpt = *!?;

pub const CreatePtrFn = *const fn (*!?) OpaqueOpt;
pub const FlowIndexesOfFn = *const fn (*!?, FileId) OpaqueOpt;

/// Shared lazily-initialized indexes for a single file during parallel checking.
pub struct SharedIndexes {
    flow: *!? = null,
    exprs_by_kind: OncePtr = OncePtr{},
    references_to_bindings: ([]const SymbolExprRef)? = null,
    references_to_this: ([]const FnExprRef)? = null,
    reads_of_fields_off_this: OncePtr = OncePtr{},
    store_index: OncePtr = OncePtr{},
    lists_of_lists: OncePtr = OncePtr{},
    inferred_types: ([]const SubjectTypeEntry)? = null,

    static fn init(flow: *!?): SharedIndexes {
        return SharedIndexes{
            flow: flow,
        };
    }

    /// Records the `lists_of_lists` answers once; subsequent calls are ignored.
    fn noteListsOfLists(*_, answers: *!?) {
        * = _.lists_of_lists.set(answers);
    }

    fn setExprsByKind(*_, by_kind: *!?) {
        * = _.exprs_by_kind.set(by_kind);
    }

    fn getOrInitExprsByKind(*_, ctx: *!?, create_fn: CreatePtrFn): *!? {
        return _.exprs_by_kind.getOrInit(ctx, create_fn);
    }
}

/// Cached `(FileId, *!?)` entry for `Checker::exprs_by_kind`.
pub struct CachedExprsByKind {
    file: FileId = 0,
    index: *!? = null,
    occupied: bool = false,
}

/// Active shared-index binding on a `Checker` instance.
pub struct ActiveSharedIndexes {
    file: FileId = 0,
    indexes: *SharedIndexes!,
}

/// Checker state and lifecycle methods managing `SharedIndexes`.
pub struct CheckerSharedIndexes {
    exprs_by_kind: [2]CachedExprsByKind = [CachedExprsByKind{}, CachedExprsByKind{}],
    shared_indexes: ActiveSharedIndexes? = null,

    static fn init(): CheckerSharedIndexes {
        return CheckerSharedIndexes{};
    }

    /// Populates `target` with flow indexes and any cached `exprs_by_kind`, then activates sharing.
    fn beginSharingIndexes(
        *_,
        file: FileId,
        flow_memo: *!?,
        flow_of_fn: FlowIndexesOfFn,
        target: *SharedIndexes!,
    ) {
        const flow = flow_of_fn(flow_memo, file);
        let tgt = target;
        unsafe {
            tgt.flow = flow;
            let i: usize = 0;
            while (i < _.exprs_by_kind.len) : (i += 1) {
                const entry = _.exprs_by_kind[i];
                if (entry.occupied && entry.file == file) {
                    tgt.setExprsByKind(entry.index);
                    break;
                }
            }
        }
        _.shareIndexes(file, target);
    }

    /// Binds `indexes` as the active shared indexes for `file`.
    fn shareIndexes(*_, file: FileId, indexes: *SharedIndexes!) {
        _.shared_indexes = ActiveSharedIndexes{
            file: file,
            indexes: indexes,
        };
    }

    /// Clears the active shared indexes binding.
    fn endSharingIndexes(*_) {
        _.shared_indexes = null;
    }

    /// Returns the active shared indexes if they belong to `file`.
    fn indexesOfParts(file: FileId): (*SharedIndexes!)? {
        if (active := _.shared_indexes) {
            if (active.file == file) {
                return active.indexes;
            }
        }
        return null;
    }

    /// Returns `ExprsByKind` for `file` from local cache, shared `OncePtr`, or `create_fn`.
    fn sharedExprsByKind(file: FileId, create_ctx: *!?, create_fn: CreatePtrFn): *!? {
        let i: usize = 0;
        while (i < _.exprs_by_kind.len) : (i += 1) {
            const entry = _.exprs_by_kind[i];
            if (entry.occupied && entry.file == file) {
                return entry.index;
            }
        }
        if (indexes := _.indexesOfParts(file)) {
            let idx = indexes;
            return unsafe { idx.getOrInitExprsByKind(create_ctx, create_fn) };
        }
        return create_fn(create_ctx);
    }
}
