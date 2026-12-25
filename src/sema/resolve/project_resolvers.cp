// Source: bun-v1.5.0 src/sema/resolve/project_resolvers.rs | Eco: standalone
//! Per-project `Resolver` memoization table keyed by `Options` pointer address, with stable element pointers.

pub type LinkId = u64;

pub enum MemoKind: u8 {
    Single,
    Sharded,
}

pub struct OptionsInfo {
    referenced_outputs_len: usize = 0,
    referenced_options_len: usize = 0,
}

/// Owned growable link list with RAII cleanup.
pub struct LinkList {
    ptr: [*]LinkId! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): LinkList {
        return LinkList{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const LinkId {
        if (_.cap_val == 0) {
            let empty: [0]LinkId = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, link: LinkId) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(LinkId, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = link;
        }
        _.len_val += 1;
    }

    fn extendSlice(*_, items: []const LinkId) {
        for (item of items) {
            _.push(item);
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub const CloneArcFn = *const fn (*!?) *!?;
pub const NewCachesFn = *const fn (MemoKind) *!?;
pub const DropArcFn = *const fn (*!?);

/// Standalone representation of a `Resolver<'h>` instance managed by `ProjectResolvers`.
pub struct ResolverState {
    session: *!? = null,
    host: *!? = null,
    options: *const OptionsInfo!,
    caches: *!? = null,
    drop_caches_fn: DropArcFn? = null,
    links: LinkList = LinkList.init(),
    links_mutex: std.Thread.Mutex = .{},
    redirect: u32 = 0,
    code: *!? = null,
    content_mappers: *!? = null,
    drop_mappers_fn: DropArcFn? = null,

    fn appendLinksTo(*_, target: *ResolverState) {
        _.links_mutex.lock();
        defer _.links_mutex.unlock();
        target.links_mutex.lock();
        defer target.links_mutex.unlock();
        target.links.extendSlice(_.links.slice());
    }

    ~init() {
        _.links.~init();
        if (f := _.drop_caches_fn) {
            if (_.caches != null) {
                f(_.caches);
                _.caches = null;
            }
        }
        if (f := _.drop_mappers_fn) {
            if (_.content_mappers != null) {
                f(_.content_mappers);
                _.content_mappers = null;
            }
        }
    }
}

/// Hooks for cloning/creating shared resolver handles (`Arc<Caches>`, `content_mappers`).
pub struct ResolverFactory {
    clone_caches_fn: CloneArcFn? = null,
    new_caches_fn: NewCachesFn? = null,
    drop_caches_fn: DropArcFn? = null,
    clone_mappers_fn: CloneArcFn? = null,
    drop_mappers_fn: DropArcFn? = null,
}

struct KeyIndexEntry {
    key: usize = 0,
    index: usize = 0,
    occupied: bool = false,
}

/// Owned open-addressing map `usize -> usize` with RAII cleanup.
struct KeyIndexMap {
    slots: [*]KeyIndexEntry! = undefined,
    cap_val: usize = 0,
    len_val: usize = 0,

    static fn init(): KeyIndexMap {
        return KeyIndexMap{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn get(key: usize): usize? {
        if (_.cap_val == 0) return null;
        const mask = _.cap_val - 1;
        let idx = (key *% 11400714819323198485) & mask;
        while (true) {
            const slot = unsafe { _.slots[idx] };
            if (!slot.occupied) return null;
            if (slot.key == key) return slot.index;
            idx = (idx + 1) & mask;
        }
    }

    fn grow(*_) {
        const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        let new_ptr: [*]KeyIndexEntry! = undefined;
        unsafe {
            let mem = std.heap.c_allocator.alloc(KeyIndexEntry, new_cap) catch @panic("OOM");
            let i: usize = 0;
            while (i < new_cap) : (i += 1) {
                mem[i] = KeyIndexEntry{};
            }
            new_ptr = mem.ptr;
        }
        const mask = new_cap - 1;
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.cap_val) : (i += 1) {
                const old_slot = unsafe { _.slots[i] };
                if (old_slot.occupied) {
                    let idx = (old_slot.key *% 11400714819323198485) & mask;
                    while (true) {
                        const dst = unsafe { new_ptr[idx] };
                        if (!dst.occupied) {
                            unsafe {
                                new_ptr[idx] = old_slot;
                            }
                            break;
                        }
                        idx = (idx + 1) & mask;
                    }
                }
            }
            unsafe {
                std.heap.c_allocator.free(_.slots[0.._.cap_val]);
            }
        }
        _.slots = new_ptr;
        _.cap_val = new_cap;
    }

    fn insert(*_, key: usize, index: usize) {
        if (_.cap_val == 0 || (_.len_val + 1) * 2 > _.cap_val) {
            _.grow();
        }
        const mask = _.cap_val - 1;
        let idx = (key *% 11400714819323198485) & mask;
        while (true) {
            const slot = unsafe { _.slots[idx] };
            if (!slot.occupied) {
                unsafe {
                    _.slots[idx] = KeyIndexEntry{
                        key: key,
                        index: index,
                        occupied: true,
                    };
                }
                _.len_val += 1;
                return;
            }
            if (slot.key == key) {
                unsafe {
                    _.slots[idx].index = index;
                }
                return;
            }
            idx = (idx + 1) & mask;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.slots[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

const BUCKET_CAP: usize = 16;

struct ResolverBucket {
    items: [BUCKET_CAP]ResolverState,
    used: usize = 0,
}

/// Append-only segmented storage guaranteeing stable element pointers across `push`.
struct ResolverAppendVec {
    buckets: [*]*ResolverBucket!! = undefined,
    bucket_count: usize = 0,
    bucket_cap: usize = 0,
    total_len: usize = 0,

    static fn init(): ResolverAppendVec {
        return ResolverAppendVec{};
    }

    fn len(): usize {
        return _.total_len;
    }

    fn push(*_, move item: ResolverState): usize {
        const index = _.total_len;
        const bucket_idx = index / BUCKET_CAP;
        const slot_idx = index % BUCKET_CAP;
        if (bucket_idx >= _.bucket_count) {
            if (_.bucket_count == _.bucket_cap) {
                const new_cap: usize = if (_.bucket_cap == 0) 4 else _.bucket_cap * 2;
                unsafe {
                    if (_.bucket_cap == 0) {
                        const mem = std.heap.c_allocator.alloc(*ResolverBucket, new_cap) catch @panic("OOM");
                        _.buckets = mem.ptr;
                        _.bucket_cap = mem.len;
                    } else {
                        const mem = std.heap.c_allocator.realloc(_.buckets[0.._.bucket_cap], new_cap) catch @panic("OOM");
                        _.buckets = mem.ptr;
                        _.bucket_cap = mem.len;
                    }
                }
            }
            unsafe {
                const b = std.heap.c_allocator.create(ResolverBucket) catch @panic("OOM");
                b.used = 0;
                _.buckets[_.bucket_count] = b;
            }
            _.bucket_count += 1;
        }
        unsafe {
            const b = _.buckets[bucket_idx];
            b.items[slot_idx] = move item;
            b.used = slot_idx + 1;
        }
        _.total_len += 1;
        return index;
    }

    fn getMut(*_, index: usize): *ResolverState! {
        const bucket_idx = index / BUCKET_CAP;
        const slot_idx = index % BUCKET_CAP;
        return unsafe { &_.buckets[bucket_idx].items[slot_idx] };
    }

    ~init() {
        let bi: usize = 0;
        while (bi < _.bucket_count) : (bi += 1) {
            unsafe {
                const b = _.buckets[bi];
                let si: usize = 0;
                while (si < b.used) : (si += 1) {
                    b.items[si].~init();
                }
                std.heap.c_allocator.destroy(b);
            }
        }
        if (_.bucket_cap > 0) {
            unsafe {
                std.heap.c_allocator.free(_.buckets[0.._.bucket_cap]);
            }
            _.bucket_cap = 0;
            _.bucket_count = 0;
            _.total_len = 0;
        }
    }
}

/// Memoizes redirected per-project `ResolverState` instances keyed by `OptionsInfo` address.
pub struct ProjectResolvers {
    mutex: std.Thread.Mutex = .{},
    index_by_key: KeyIndexMap = KeyIndexMap.init(),
    values: ResolverAppendVec = ResolverAppendVec.init(),

    static fn init(): ProjectResolvers {
        return ProjectResolvers{};
    }

    fn resolverFor(
        *_,
        program: *const ResolverState!,
        options: *const OptionsInfo!,
        factory: ResolverFactory,
    ): *const ResolverState! {
        std.debug.assert(unsafe { program.redirect == 0 });
        const prog_opts = unsafe { program.options };
        if (unsafe { @intFromPtr(options) == @intFromPtr(prog_opts) }) {
            return program;
        }
        const key = unsafe { @intFromPtr(options) };
        _.mutex.lock();
        defer _.mutex.unlock();

        if (at := _.index_by_key.get(key)) {
            return _.values.getMut(at);
        }

        const shares_caches = unsafe { prog_opts.referenced_outputs_len == 0 && options.referenced_outputs_len == 0 };
        const first_redirect: u32 = 1 + @as(u32, @intCast(unsafe { prog_opts.referenced_options_len }));

        let caches: *!? = null;
        if (shares_caches) {
            if (clone_fn := factory.clone_caches_fn) {
                caches = clone_fn(unsafe { program.caches });
            } else {
                caches = unsafe { program.caches };
            }
        } else {
            if (new_fn := factory.new_caches_fn) {
                caches = new_fn(.Sharded);
            }
        }

        let content_mappers: *!? = null;
        if (clone_mappers := factory.clone_mappers_fn) {
            content_mappers = clone_mappers(unsafe { program.content_mappers });
        } else {
            content_mappers = unsafe { program.content_mappers };
        }

        const redirect_id: u32 = first_redirect + @as(u32, @intCast(_.index_by_key.len()));
        const at = _.values.push(ResolverState{
            session: unsafe { program.session },
            host: unsafe { program.host },
            options: options,
            caches: caches,
            drop_caches_fn: factory.drop_caches_fn,
            links: LinkList.init(),
            links_mutex: .{},
            redirect: redirect_id,
            code: null,
            content_mappers: content_mappers,
            drop_mappers_fn: factory.drop_mappers_fn,
        });
        _.index_by_key.insert(key, at);
        return _.values.getMut(at);
    }

    fn addLinksTo(*_, program: *ResolverState) {
        _.mutex.lock();
        defer _.mutex.unlock();
        let at: usize = 0;
        const count = _.values.len();
        while (at < count) : (at += 1) {
            const entry_ptr = _.values.getMut(at);
            unsafe {
                entry_ptr.appendLinksTo(program);
            }
        }
    }

    ~init() {
        _.values.~init();
        _.index_by_key.~init();
    }
}
