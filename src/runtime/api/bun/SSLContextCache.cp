// Source: bun-v1.5.0 src/runtime/api/bun/SSLContextCache.rs | Eco: bun-only
import bun from "bun";

const jsc = bun.jsc;
const uws = bun.uws;
const BoringSSL = bun.BoringSSL.c;
const SSLConfig = jsc.API.ServerConfig.SSLConfig;

pub const Digest = [32]u8;
const KEPT: usize = 16;

/// SHA-256 output is uniformly distributed, so the first 4 bytes are a perfect
/// bucket hash — no need to re-Wyhash 32 bytes (what AutoContext would do).
/// `eql` still compares the full digest. `store_hash = false` since recompute
/// is a single load.
pub struct DigestContext {
    fn hash(_: @This(), k: Digest): u32 {
        return std.mem.readInt(u32, k[0..4], .little);
    }
    fn eql(_: @This(), a: Digest, b: Digest, _: usize): bool {
        return bun.strings.eqlLong(&a, &b, false);
    }
}

pub struct MutexGuard {
    mutex: *bun.Mutex!,
    static fn lock(m: *bun.Mutex!): MutexGuard {
        m.lock();
        return { mutex: m };
    }
    ~init() {
        _.mutex.unlock();
    }
}

pub struct Entry {
    /// Nulled by `bun_ssl_ctx_cache_on_free` when BoringSSL drops the last
    /// ref. Tombstoned entries are reclaimed on the next `getOrCreate` for the
    /// same digest, or by the periodic compact.
    ctx: (*BoringSSL.SSL_CTX)?,
    owner: *SSLContextCache,
    server_refs: u32 = 0,
}

@root struct SSLContextCache {
    //! Process/VM-scoped weak cache of `SSL_CTX*` keyed by config digest.
    //!
    //! The map holds **zero** refs on the cached `SSL_CTX*`. An `SSL_CTX` ex_data
    //! slot stores a back-pointer to the heap `Entry`; BoringSSL's `CRYPTO_EX_free`
    //! callback (registered once in `openssl.c`'s `us_ex_idx_init`) tombstones the
    //! entry (`entry.ctx = null`) when the real refcount hits 0. The next
    //! `getOrCreate` for that digest sees the tombstone and rebuilds.
    //!
    //! Race-freedom relies on the per-VM instance only being touched from the JS
    //! thread: every consumer's `SSL_CTX_free` (socket close, `owned_ssl_ctx`
    //! deinit, `SecureContext.finalize`) runs there — JSC sweeps destructible
    //! objects on the mutator, not heap-helper, thread. The mutex makes the
    //! tombstone-write / `getOrCreate`-load+`up_ref` ordering explicit and
    //! protects against any future caller that does free off-thread; the lock is
    //! uncontended in practice.
    //!
    //! This subsumes the per-consumer `createSSLContext` calls (Postgres, MySQL,
    //! Valkey, `Bun.connect`, `upgradeTLS`, WebSocket client) and the JS-side
    //! `tls.ts` SHA-256/WeakRef memo: every path that turns an `SSLConfig` into an
    //! `SSL_CTX*` goes through here, so one config = one CTX per process.

    map: std.ArrayHashMap(Digest, *Entry, DigestContext, false) = std.ArrayHashMap(Digest, *Entry, DigestContext, false).init(bun.default_allocator),
    mutex: bun.Mutex = {},
    ops_since_compact: u32 = 0,
    kept: [KEPT](*BoringSSL.SSL_CTX)? = @splat(null),

    fn keepLocked(*_, ctx: *BoringSSL.SSL_CTX): (*BoringSSL.SSL_CTX)? {
        let i: usize = 0;
        while (i < KEPT) : (i += 1) {
            if (_.kept[i] == ctx) {
                let j = i;
                while (j > 0) : (j -= 1) {
                    _.kept[j] = _.kept[j - 1];
                }
                _.kept[0] = ctx;
                return null;
            }
        }
        const evicted = _.kept[KEPT - 1];
        let j: usize = KEPT - 1;
        while (j > 0) : (j -= 1) {
            _.kept[j] = _.kept[j - 1];
        }
        * = BoringSSL.SSL_CTX_up_ref(ctx);
        _.kept[0] = ctx;
        return evicted;
    }

    pub fn getOrCreateForClient(
        *_,
        opts: uws.SocketContext.BunSocketContextOptions,
        e: *uws.create_bun_socket_error_t,
    ): (*BoringSSL.SSL_CTX)? {
        const ctx = _.getOrCreateDigest(opts, opts.digest(), e) ?? return null;
        if (!opts.readsFiles()) {
            let evicted: (*BoringSSL.SSL_CTX)? = null;
            {
                const _guard = MutexGuard.lock(&_.mutex);
                evicted = _.keepLocked(ctx);
            }
            if (ev := evicted) {
                BoringSSL.SSL_CTX_free(ev);
            }
        }
        return ctx;
    }

    pub fn getOrCreateForServer(
        *_,
        config: *const SSLConfig,
        e: *uws.create_bun_socket_error_t,
    ): (*BoringSSL.SSL_CTX)? {
        const opts = config.asUSockets();
        if (opts.readsFiles()) {
            return opts.createSSLContext(e);
        }
        let h = std.crypto.hash.sha2.Sha256.init(.{});
        h.update("server");
        const base_d = opts.digest();
        h.update(&base_d);
        let d: Digest = undefined;
        h.final(&d);
        const ctx_opt = _.getOrCreateDigest(opts, d, e);
        if (ctx := ctx_opt) {
            _.mutex.lock();
            const raw = BoringSSL.SSL_CTX_get_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx());
            if (raw != null) {
                const entry: *Entry = unsafe { @ptrCast(@alignCast(raw)) };
                if (entry.ctx == ctx) {
                    entry.server_refs += 1;
                }
            }
            _.mutex.unlock();
        }
        return ctx_opt;
    }

    pub fn releaseServer(*_, ctx: *BoringSSL.SSL_CTX) {
        _.mutex.lock();
        const raw = BoringSSL.SSL_CTX_get_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx());
        if (raw != null) {
            const entry: *Entry = unsafe { @ptrCast(@alignCast(raw)) };
            if (entry.ctx == ctx) {
                if (entry.server_refs > 0) {
                    entry.server_refs -= 1;
                }
                if (entry.server_refs == 0) {
                    entry.ctx = null;
                    * = BoringSSL.SSL_CTX_set_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx(), null);
                }
            }
        }
        _.mutex.unlock();
        BoringSSL.SSL_CTX_free(ctx);
    }

    /// Returns +1 ref; caller must `SSL_CTX_free`. The map itself holds no ref.
    pub fn getOrCreate(
        *_,
        config: *const SSLConfig,
        e: *uws.create_bun_socket_error_t,
    ): (*BoringSSL.SSL_CTX)? {
        return _.getOrCreateForClient(config.asUSockets(), e);
    }

    /// Variant for callers that already projected to `BunSocketContextOptions`
    /// (e.g. via `asUSocketsForClientVerification()`).
    pub fn getOrCreateOpts(
        *_,
        opts: uws.SocketContext.BunSocketContextOptions,
        e: *uws.create_bun_socket_error_t,
    ): (*BoringSSL.SSL_CTX)? {
        return _.getOrCreateForClient(opts, e);
    }

    /// Core entry — `d` already computed by caller. `SecureContext.intern()`
    /// threads its WeakGCMap key through here so the SHA-256 runs once total
    /// instead of three times on a miss.
    pub fn getOrCreateDigest(
        *_,
        opts: uws.SocketContext.BunSocketContextOptions,
        d: Digest,
        e: *uws.create_bun_socket_error_t,
    ): (*BoringSSL.SSL_CTX)? {
        {
            const _guard = MutexGuard.lock(&_.mutex);
            if (entry := _.map.get(d)) {
                if (ctx := entry.ctx) {
                    * = BoringSSL.SSL_CTX_up_ref(ctx);
                    return ctx;
                }
            }
        }

        // Miss (or tombstoned): build outside the lock. `createSSLContext` does
        // file I/O / cert parsing and on Windows the system-CA load — none of
        // which has a reason to serialize, and holding a non-reentrant SRWLock
        // across an SSL_CTX_free that *did* tombstone would self-deadlock.
        const ctx_opt = opts.createSSLContext(e);
        if (ctx_opt == null) return null;
        const ctx = ctx_opt.?;

        const _guard = MutexGuard.lock(&_.mutex);

        // Re-check: another caller may have inserted while we were building.
        // Prefer the already-cached one and drop ours so callers converge.
        const gop = bun.handleOom(_.map.getOrPut(d));
        if (gop.found_existing) {
            const entry = gop.value_ptr.*;
            if (existing := entry.ctx) {
                * = BoringSSL.SSL_CTX_up_ref(existing);
                BoringSSL.SSL_CTX_free(ctx);
                return existing;
            }
            // Tombstone — adopt the rebuilt CTX into the existing slot.
            // SSL_CTX_set_ex_data only fails on OOM (Bun crashes anyway), but if
            // it did, the entry would never tombstone and `entry.ctx` would dangle
            // after the CTX is freed. Don't cache it; caller still owns the ref.
            if (BoringSSL.SSL_CTX_set_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx(), entry) != 1) return ctx;
            entry.ctx = ctx;
            return ctx;
        }

        const entry = bun.new(Entry, { ctx: ctx, owner: _, server_refs: 0 });
        gop.value_ptr.* = entry;
        if (BoringSSL.SSL_CTX_set_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx(), entry) != 1) {
            * = _.map.swapRemove(d);
            bun.destroy(entry);
            return ctx;
        }

        _.ops_since_compact += 1;
        if (_.ops_since_compact > 16) {
            _.ops_since_compact = 0;
            _.compactLocked();
        }
        return ctx;
    }

    /// Reclaim tombstoned entries. Locked variant — callers hold `self.mutex`.
    fn compactLocked(*_) {
        let i: usize = 0;
        while (i < _.map.count()) {
            const entry = _.map.values()[i];
            if (entry.ctx == null) {
                bun.destroy(entry);
                _.map.swapRemoveAt(i);
            } else i += 1;
        }
    }

    /// VM teardown. Clears each live entry's ex_data so the eventual
    /// `SSL_CTX_free` (from sockets/SecureContexts that outlive RareData) doesn't
    /// dereference the freed `Entry`/map. Map itself holds no refs, so no
    /// `SSL_CTX_free` here.
    pub fn deinit(*_) {
        let local_kept: [KEPT](*BoringSSL.SSL_CTX)? = @splat(null);
        {
            const _guard = MutexGuard.lock(&_.mutex);
            local_kept = _.kept;
            _.kept = @splat(null);
            for (entry of _.map.values()) {
                if (ctx := entry.ctx) {
                    * = BoringSSL.SSL_CTX_set_ex_data(ctx, c.us_ssl_ctx_cache_ex_idx(), null);
                }
                bun.destroy(entry);
            }
            _.map.deinit();
        }
        for (slot of local_kept) {
            if (ctx := slot) {
                BoringSSL.SSL_CTX_free(ctx);
            }
        }
    }
}

pub struct c {
    /// Registered alongside the other usockets ex_data slots in
    /// `us_ex_idx_init` (pthread_once-guarded).
    pub extern fn us_ssl_ctx_cache_ex_idx(): c_int;
}

/// `CRYPTO_EX_free` for the cache slot. `ptr` is the `*Entry` we stashed via
/// `SSL_CTX_set_ex_data` (null for CTXs that never went through the cache —
/// e.g. `HTTPThread`'s, or build-fail paths). Runs synchronously inside
/// whichever `SSL_CTX_free` took the refcount to zero, on that caller's
/// thread; for the per-VM cache that's always the JS thread.
@export @c fn bun_ssl_ctx_cache_on_free(
    parent: *!?,
    ptr: *!?,
    ad: [*c]BoringSSL.CRYPTO_EX_DATA,
    index: c_int,
    argl: c_long,
    argp: *!?,
) {
    * = parent;
    * = ad;
    * = index;
    * = argl;
    * = argp;
    if (ptr == null) return;
    const p = ptr.?;
    const entry: *Entry = unsafe { @ptrCast(@alignCast(p)) };
    const _guard = MutexGuard.lock(&entry.owner.mutex);
    entry.ctx = null;
}

comptime {
    // Force into the link even though nothing in Zig calls it — `openssl.c`
    // references it as the `CRYPTO_EX_free` for `us_ctx_cache_ex_idx`.
    * = &bun_ssl_ctx_cache_on_free;
}
