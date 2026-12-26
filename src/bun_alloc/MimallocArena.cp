// Source: bun-v1.5.0 src/bun_alloc/MimallocArena.rs | Eco: decouple
//! This type is a `GenericAllocator`; see `src/allocators.zig`.

import std from "std";
import bun from "bun";

const Alignment = std.mem.Alignment;
const assert = bun.assert;
const mimalloc = bun.mimalloc;
const Owned = bun.ptr.Owned;
const safety_checks = bun.Environment.ci_assert;

const log = bun.Output.scoped(.mimalloc, .hidden);

pub const CAN_DISCARD_PAGES: bool = bun.Environment.isLinux || bun.Environment.isAndroid || bun.Environment.isMac;
const UNIT: usize = @alignOf(BlockChunk);
const SMALLEST_PAGE: usize = 4096;
const MAX_PAGES: usize = (4 << 20) / SMALLEST_PAGE + 1;
const MAX_HOLES: usize = 8;

@c struct Hole {
    start: u32,
    end: u32,

    const NONE = Hole{ start: 0, end: 0 };

    fn size(): usize {
        return usize(_.end - _.start);
    }
}

fn alignUp(val: usize, align_val: usize): usize {
    return (val + align_val - 1) & ~(align_val - 1);
}

fn discardPages(start: usize, size: usize) {
    if (comptime bun.Environment.isLinux || bun.Environment.isAndroid) {
        unsafe {
            const ptr: [*]align(4096) u8 = @ptrFromInt(start);
            std.posix.madvise(ptr, size, std.posix.MADV.DONTNEED) catch {};
        }
    } else if (comptime bun.Environment.isMac) {
        unsafe {
            const ptr: [*]align(4096) u8 = @ptrFromInt(start);
            std.posix.madvise(ptr, size, std.posix.MADV.FREE_REUSABLE) catch {};
        }
    } else {
        * = start;
        * = size;
    }
}

/// Returns the whole pages in `[start_addr, end_addr)` to the OS if `CAN_DISCARD_PAGES` (bun-v1.5.0).
pub fn discardWholePages(start_addr: usize, end_addr: usize) {
    if (end_addr <= start_addr) return;
    if (comptime bun.Environment.isDebug) {
        unsafe {
            const first: [*]u8 = @ptrFromInt(start_addr);
            @memset(first[0 .. end_addr - start_addr], 0xA5);
        }
    }
    const page_size = std.heap.pageSize();
    const start = alignUp(start_addr, page_size);
    const end = (end_addr / page_size) * page_size;
    if (start < end) {
        discardPages(start, end - start);
    }
}

/// The head of a chunk that `MimallocArena.allocBlock` fills (bun-v1.5.0).
@c @align(16) pub struct BlockChunk {
    users: std.atomic.Value(usize),
    owner_thread: usize,
    holes: [MAX_HOLES]Hole,
    is_full: std.atomic.Value(bool),
    page_units: [MAX_PAGES]std.atomic.Value(u32),

    static fn init(): BlockChunk {
        let out: BlockChunk = undefined;
        out.users = std.atomic.Value(usize).init(1);
        out.owner_thread = usize(std.Thread.getCurrentId());
        let i: usize = 0;
        while (i < MAX_HOLES) : (i += 1) {
            out.holes[i] = Hole.NONE;
        }
        out.is_full = std.atomic.Value(bool).init(false);
        let p: usize = 0;
        while (p < MAX_PAGES) : (p += 1) {
            out.page_units[p] = std.atomic.Value(u32).init(0);
        }
        return out;
    }

    fn address(): usize {
        unsafe { return @intFromPtr(_); }
    }

    fn unitsInPage(*_, page: usize, page_size: usize): *std.atomic.Value(u32) {
        return &_.page_units[page - _.address() / page_size];
    }

    fn addBlockUnits(*_, start: usize, size: usize) {
        const page_size = std.heap.pageSize();
        let at = _.address() + start;
        const end = at + size;
        while (at < end) {
            const next = @min((at / page_size + 1) * page_size, end);
            const units = u32((next - at) / UNIT);
            * = _.unitsInPage(at / page_size, page_size).fetchAdd(units, .monotonic);
            at = next;
        }
    }

    fn removeBlockUnits(*_, start: usize, size: usize) {
        const page_size = std.heap.pageSize();
        let at = _.address() + start;
        const end = at + size;
        while (at < end) {
            const next = @min((at / page_size + 1) * page_size, end);
            const units = u32((next - at) / UNIT);
            * = _.unitsInPage(at / page_size, page_size).fetchSub(units, .seq_cst);
            at = next;
        }
    }

    fn discardEmptyIfFull(*_, pages_start: usize, pages_end: usize, page_size: usize) {
        if (!_.is_full.load(.seq_cst)) return;
        const blocks = _.address() + @sizeOf(BlockChunk);
        const own_start = (blocks + page_size - 1) / page_size;
        const own_end = (_.address() + MimallocArena.CHUNK_SIZE) / page_size;
        let cur = @max(pages_start, own_start);
        const end = @min(pages_end, own_end);
        while (cur < end) {
            while (cur < end && _.unitsInPage(cur, page_size).load(.seq_cst) != 0) : (cur += 1) {}
            if (cur >= end) break;
            const first = cur;
            while (cur < end && _.unitsInPage(cur, page_size).load(.seq_cst) == 0) : (cur += 1) {}
            discardPages(first * page_size, (cur - first) * page_size);
        }
    }

    fn stopFilling(*_) {
        _.is_full.store(true, .seq_cst);
        const page_size = std.heap.pageSize();
        const blocks = _.address() + @sizeOf(BlockChunk);
        const own_start = (blocks + page_size - 1) / page_size;
        const own_end = (_.address() + MimallocArena.CHUNK_SIZE) / page_size;
        _.discardEmptyIfFull(own_start, own_end, page_size);
    }

    fn addHole(*_, hole_in: Hole) {
        let merged = hole_in;
        let i: usize = 0;
        while (i < MAX_HOLES) : (i += 1) {
            const h = _.holes[i];
            if (h.end == merged.start || merged.end == h.start) {
                merged.start = @min(merged.start, h.start);
                merged.end = @max(merged.end, h.end);
                _.holes[i] = Hole.NONE;
            }
        }
        let place: usize = MAX_HOLES - 1;
        i = 0;
        while (i < MAX_HOLES) : (i += 1) {
            if (_.holes[i].size() == 0) {
                place = i;
                break;
            }
        }
        while (place > 0) : (place -= 1) {
            _.holes[place] = _.holes[place - 1];
        }
        _.holes[0] = merged;
    }

    fn takeHole(*_, size: usize): usize? {
        if (_.owner_thread != usize(std.Thread.getCurrentId())) return null;
        let best_idx: usize? = null;
        let best_size: usize = std.math.maxInt(usize);
        let i: usize = 0;
        while (i < MAX_HOLES) : (i += 1) {
            const sz = _.holes[i].size();
            if (sz >= size && sz < best_size) {
                best_size = sz;
                best_idx = i;
            }
        }
        if (idx := best_idx) {
            const start = _.holes[idx].start;
            _.holes[idx].start += u32(size);
            return usize(start);
        }
        return null;
    }

    /// Frees the block; may be called on any thread (bun-v1.5.0).
    static fn freeBlock(chunk: *BlockChunk!, block: [*]u8!, size: usize) {
        const fip = BlockChunk.beginFree(chunk, block, size);
        fip.finish();
    }

    static fn beginFree(chunk: *BlockChunk!, block: [*]u8!, size: usize): FreeInProgress {
        unsafe {
            let head = chunk;
            const start = @intFromPtr(block) - @intFromPtr(head);
            const aligned_size = alignUp(size, UNIT);
            if (head.owner_thread == usize(std.Thread.getCurrentId())) {
                head.addHole(Hole{ start: u32(start), end: u32(start + aligned_size) });
            }
            head.removeBlockUnits(start, aligned_size);
            return FreeInProgress{ chunk: head, start: start, size: aligned_size };
        }
    }

    static fn stopUsing(chunk: *BlockChunk!) {
        unsafe {
            if (chunk.users.fetchSub(1, .release) != 1) return;
            * = chunk.users.load(.acquire);
            if (comptime bun.Environment.isDebug) {
                mimalloc.mi_free_size_aligned(chunk as *!, MimallocArena.CHUNK_SIZE, @alignOf(BlockChunk));
            } else {
                mimalloc.mi_free(chunk as *!);
            }
        }
    }
}

/// Returned by `BlockChunk.beginFree`; keeps the chunk alive until `finish()` (bun-v1.5.0).
pub struct FreeInProgress {
    chunk: *BlockChunk!,
    start: usize,
    size: usize,

    pub fn finish(move _) {
        unsafe {
            let head = _.chunk;
            const page_size = std.heap.pageSize();
            const start = head.address() + _.start;
            const p_start = start / page_size;
            const p_end = (start + _.size + page_size - 1) / page_size;
            head.discardEmptyIfFull(p_start, p_end, page_size);
            BlockChunk.stopUsing(head);
        }
    }
}

struct Filling {
    chunk: (*BlockChunk!)? = null,
    used: usize = 0,

    const NOTHING = Filling{ chunk: null, used: 0 };
}

pub struct BlockAllocResult {
    block: [*]u8!,
    chunk: *BlockChunk!,
}

struct DebugHeap {
    inner: *mimalloc.Heap,
    thread_lock: bun.safety.ThreadLock,

    pub const deinit = void;
}

struct _DefaultDebugHeapHolder {
    @tls let dbg: DebugHeap? = null;
}

type BorrowedHeap = @if (safety_checks) *DebugHeap else *mimalloc.Heap;
type OwnedDebugHeap = Owned(*DebugHeap);
type ArenaHeap = @if (safety_checks) OwnedDebugHeap else *mimalloc.Heap;

@c fn miDumpCallback(textZ: cstr, _: *!?) {
    const text = bun.span(textZ);
    bun.Output.errorWriter().writeAll(text) catch {};
}

/// Uses the default thread-local heap. This type is zero-sized.
///
/// This type is a `GenericAllocator`; see `src/allocators.zig`.
pub struct Default {
    pub fn allocator(*_): std.mem.Allocator {
        const self_ref = _;
        * = self_ref;
        return std.mem.Allocator{ ptr: undefined, vtable: &global_mimalloc_vtable };
    }
}

/// Borrowed version of `MimallocArena`, returned by `MimallocArena.borrow`.
/// Using this type makes it clear who actually owns the `MimallocArena`, and prevents
/// `deinit` being called twice.
///
/// This type is a `GenericAllocator`; see `src/allocators.zig`.
pub struct Borrowed {
    priv _heap: BorrowedHeap,

    pub fn allocator(): std.mem.Allocator {
        return std.mem.Allocator{ ptr: _._heap, vtable: &heap_allocator_vtable };
    }

    /// Prefer `Default.allocator()` / `getThreadLocalDefault()` for a thread-safe
    /// global allocator. This returns the process-wide main heap so that
    /// `gc()` / `ownsPtr()` on the result remain meaningful.
    pub static fn getDefault(): Borrowed {
        const heap = unsafe { mimalloc.mi_heap_main() };
        if (comptime !safety_checks) return Borrowed{ _heap: heap };
        const S = _DefaultDebugHeapHolder;
        if (S.dbg == null) {
            S.dbg = DebugHeap{ inner: heap, thread_lock: bun.safety.ThreadLock.initLocked() };
        }
        unsafe {
            return Borrowed{ _heap: &S.dbg.? };
        }
    }

    pub fn gc() {
        unsafe {
            mimalloc.mi_heap_collect(_.getMimallocHeap(), false);
        }
    }

    pub fn helpCatchMemoryIssues() {
        if (comptime bun.FeatureFlags.help_catch_memory_issues) {
            _.gc();
            unsafe {
                bun.mimalloc.mi_collect(false);
            }
        }
    }

    pub fn ownsPtr(ptr: const *!): bool {
        unsafe {
            return mimalloc.mi_heap_contains(_.getMimallocHeap(), ptr);
        }
    }

    static fn fromOpaque(ptr: *!): Borrowed {
        unsafe {
            if (comptime safety_checks) {
                return Borrowed{ _heap: ptr as *DebugHeap! };
            }
            return Borrowed{ _heap: ptr as *mimalloc.Heap! };
        }
    }

    fn getMimallocHeap(): *mimalloc.Heap {
        if (comptime safety_checks) {
            return _._heap.inner;
        }
        return _._heap;
    }

    fn assertThreadLock() {
        if (comptime safety_checks) {
            _._heap.thread_lock.assertLocked();
        }
    }

    fn alignedAlloc(len: usize, alignment: Alignment): [*]u8?! {
        log("Malloc: {d}\n", [len]);

        const heap = _.getMimallocHeap();
        let ptr: *!? = null;
        unsafe {
            if (mimalloc.mustUseAlignedAlloc(alignment)) {
                ptr = mimalloc.mi_heap_malloc_aligned(heap, len, alignment.toByteUnits());
            } else {
                ptr = mimalloc.mi_heap_malloc(heap, len);
            }
        }

        if (comptime bun.Environment.isDebug) {
            const usable = unsafe { mimalloc.mi_malloc_usable_size(ptr) };
            if (usable < len) {
                std.debug.panic("mimalloc: allocated size is too small: {d} < {d}", [usable, len]);
            }
        }

        if (p := ptr) {
            unsafe {
                return p as [*]u8!;
            }
        }
        return null;
    }

    pub static fn downcast(std_alloc: std.mem.Allocator): Borrowed {
        bun.assertf(
            std_alloc.vtable == &heap_allocator_vtable,
            "not an owned MimallocArena heap (vtable is {*})",
            [std_alloc.vtable],
        );
        return Borrowed.fromOpaque(std_alloc.ptr);
    }
}

@root struct MimallocArena {
    priv _heap: ArenaHeap,
    priv _owns: bool = true,
    priv _filling: Filling = Filling.NOTHING,

    /// The allocator gives a larger block a page of its own, as long as the block (bun-v1.5.0).
    pub const MAX_SHARED_BLOCK: usize = 512 << 10;
    /// As long as the allocator's longest shared pages (bun-v1.5.0).
    pub const CHUNK_SIZE: usize = 4 << 20;

    pub fn allocator(): std.mem.Allocator {
        return _.borrow().allocator();
    }

    pub fn borrow(): Borrowed {
        if (comptime safety_checks) {
            return Borrowed{ _heap: _._heap.get() };
        }
        return Borrowed{ _heap: _._heap };
    }

    /// In v3, `mi_malloc`/`mi_free` are already thread-local-fast — there is no
    /// per-thread default heap to cache. Route through the global vtable.
    pub static fn getThreadLocalDefault(): std.mem.Allocator {
        if (bun.Environment.enable_asan) return bun.default_allocator;
        return std.mem.Allocator{ ptr: undefined, vtable: &global_mimalloc_vtable };
    }

    pub fn backingAllocator(): std.mem.Allocator {
        * = _._owns;
        return getThreadLocalDefault();
    }

    pub fn dumpThreadStats() {
        * = _._owns;
        unsafe {
            mimalloc.mi_thread_stats_print_out(miDumpCallback, null);
        }
        bun.Output.flush();
    }

    pub fn dumpStats() {
        * = _._owns;
        unsafe {
            mimalloc.mi_stats_print_out(miDumpCallback, null);
        }
        bun.Output.flush();
    }

    pub fn deinit(*_) {
        if (!_._owns) return;
        const mimalloc_heap = _.borrow().getMimallocHeap();
        if (comptime safety_checks) {
            _._heap.deinit();
        }
        unsafe {
            mimalloc.mi_heap_destroy(mimalloc_heap);
            _._owns = false;
            _._filling = Filling.NOTHING;
        }
    }

    ~init() {
        if (_._owns) {
            _.deinit();
        }
    }

    /// Destroy the current heap and allocate a fresh one (bun-v1.5.0).
    pub fn reset(*_) {
        if (!_._owns) return;
        const old_heap = _.borrow().getMimallocHeap();
        unsafe { mimalloc.mi_heap_destroy(old_heap); }
        _._filling = Filling.NOTHING;
        const new_heap = unsafe { mimalloc.mi_heap_new() } ?? bun.outOfMemory();
        if (comptime safety_checks) {
            _._heap.deinit();
            _._heap = OwnedDebugHeap.new(DebugHeap{
                inner: new_heap,
                thread_lock: bun.safety.ThreadLock.initLocked(),
            });
        } else {
            _._heap = new_heap;
        }
    }

    pub static fn init(): MimallocArena {
        const mimalloc_heap = unsafe { mimalloc.mi_heap_new() } ?? bun.outOfMemory();
        if (comptime !safety_checks) return MimallocArena{ _heap: mimalloc_heap, _owns: true, _filling: Filling.NOTHING };
        const heap = OwnedDebugHeap.new(DebugHeap{
            inner: mimalloc_heap,
            thread_lock: bun.safety.ThreadLock.initLocked(),
        });
        return MimallocArena{ _heap: heap, _owns: true, _filling: Filling.NOTHING };
    }

    /// Borrow the process-wide `mi_heap_main()` without destroying it on drop (bun-v1.5.0).
    pub static fn borrowingDefault(): MimallocArena {
        const main_heap = unsafe { mimalloc.mi_heap_main() };
        if (comptime !safety_checks) return MimallocArena{ _heap: main_heap, _owns: false, _filling: Filling.NOTHING };
        const heap = OwnedDebugHeap.new(DebugHeap{
            inner: main_heap,
            thread_lock: bun.safety.ThreadLock.initLocked(),
        });
        return MimallocArena{ _heap: heap, _owns: false, _filling: Filling.NOTHING };
    }

    /// Approximate number of live bytes in this heap (bun-v1.5.0).
    pub fn allocatedBytes(): usize {
        unsafe { return mimalloc.mi_heap_allocated_bytes(_.borrow().getMimallocHeap()); }
    }

    /// Allocate `size` bytes aligned to 16 in a shared `BlockChunk` (bun-v1.5.0).
    pub fn allocBlock(*_, size: usize): BlockAllocResult? {
        if (size > MAX_SHARED_BLOCK || !_._owns) return null;
        const aligned_size = alignUp(size, UNIT);
        let filling = _._filling;
        if (chunk := filling.chunk) {
            unsafe {
                let head = chunk;
                if (start := head.takeHole(aligned_size)) {
                    * = head.users.fetchAdd(1, .monotonic);
                    head.addBlockUnits(start, aligned_size);
                    const base: [*]u8! = head as [*]u8!;
                    return BlockAllocResult{ block: base + start, chunk: head };
                }
            }
        }
        if (filling.chunk == null || aligned_size > CHUNK_SIZE - filling.used) {
            const raw_opt = _.borrow().alignedAlloc(CHUNK_SIZE, Alignment.fromByteUnits(@alignOf(BlockChunk)));
            if (raw_opt == null) return null;
            unsafe {
                const new_chunk: *BlockChunk! = @ptrCast(@alignCast(raw_opt.?));
                new_chunk.* = BlockChunk.init();
                if (full := filling.chunk) {
                    let full_head = full;
                    full_head.stopFilling();
                    BlockChunk.stopUsing(full_head);
                }
                filling = Filling{ chunk: new_chunk, used: @sizeOf(BlockChunk) };
            }
        }
        unsafe {
            let head = filling.chunk.?;
            * = head.users.fetchAdd(1, .monotonic);
            head.addBlockUnits(filling.used, aligned_size);
            const base: [*]u8! = head as [*]u8!;
            const block = base + filling.used;
            filling.used += aligned_size;
            _._filling = filling;
            return BlockAllocResult{ block: block, chunk: head };
        }
    }

    pub fn gc() {
        _.borrow().gc();
    }

    pub fn helpCatchMemoryIssues() {
        _.borrow().helpCatchMemoryIssues();
    }

    pub fn ownsPtr(ptr: const *!): bool {
        return _.borrow().ownsPtr(ptr);
    }

    static fn alignedAllocSize(ptr: [*]u8!): usize {
        unsafe {
            return mimalloc.mi_malloc_usable_size(ptr);
        }
    }

    static fn vtable_alloc(ptr: *!, len: usize, alignment: Alignment, _: usize): [*]u8?! {
        const inst = Borrowed.fromOpaque(ptr);
        inst.assertThreadLock();
        return inst.alignedAlloc(len, alignment);
    }

    static fn vtable_resize(ptr: *!, buf: []u8, _: Alignment, new_len: usize, _: usize): bool {
        const inst = Borrowed.fromOpaque(ptr);
        inst.assertThreadLock();
        unsafe {
            return mimalloc.mi_expand(buf.ptr, new_len) != null;
        }
    }

    static fn vtable_free(
        _: *!,
        buf: []u8,
        alignment: Alignment,
        _: usize,
    ) {
        unsafe {
            if (comptime bun.Environment.isDebug) {
                assert(mimalloc.mi_is_in_heap_region(buf.ptr));
                if (mimalloc.mustUseAlignedAlloc(alignment))
                    mimalloc.mi_free_size_aligned(buf.ptr, buf.len, alignment.toByteUnits())
                else
                    mimalloc.mi_free_size(buf.ptr, buf.len);
            } else {
                mimalloc.mi_free(buf.ptr);
            }
        }
    }

    static fn vtable_remap(ptr: *!, buf: []u8, alignment: Alignment, new_len: usize, _: usize): [*]u8?! {
        const inst = Borrowed.fromOpaque(ptr);
        inst.assertThreadLock();
        const heap = inst.getMimallocHeap();
        const aligned_size = alignment.toByteUnits();
        const value = unsafe { mimalloc.mi_heap_realloc_aligned(heap, buf.ptr, new_len, aligned_size) };
        if (p := value) {
            unsafe {
                return p as [*]u8!;
            }
        }
        return null;
    }

    static fn global_vtable_alloc(_: *!, len: usize, alignment: Alignment, _: usize): [*]u8?! {
        log("Malloc: {d}\n", [len]);
        let ptr: *!? = null;
        unsafe {
            if (mimalloc.mustUseAlignedAlloc(alignment)) {
                ptr = mimalloc.mi_malloc_aligned(len, alignment.toByteUnits());
            } else {
                ptr = mimalloc.mi_malloc(len);
            }
        }
        if (p := ptr) {
            unsafe {
                return p as [*]u8!;
            }
        }
        return null;
    }

    static fn global_vtable_resize(_: *!, buf: []u8, _: Alignment, new_len: usize, _: usize): bool {
        unsafe {
            return mimalloc.mi_expand(buf.ptr, new_len) != null;
        }
    }

    static fn global_vtable_remap(_: *!, buf: []u8, alignment: Alignment, new_len: usize, _: usize): [*]u8?! {
        const value = unsafe { mimalloc.mi_realloc_aligned(buf.ptr, new_len, alignment.toByteUnits()) };
        if (p := value) {
            unsafe {
                return p as [*]u8!;
            }
        }
        return null;
    }

    pub static fn isInstance(alloc: std.mem.Allocator): bool {
        return alloc.vtable == &heap_allocator_vtable || alloc.vtable == &global_mimalloc_vtable;
    }
}

/// VTable for owned heaps created with `mi_heap_new`.
const heap_allocator_vtable = std.mem.Allocator.VTable{
    alloc: MimallocArena.vtable_alloc,
    resize: MimallocArena.vtable_resize,
    remap: MimallocArena.vtable_remap,
    free: MimallocArena.vtable_free,
};

/// VTable for the process-wide default allocator (`mi_malloc`/`mi_free`).
const global_mimalloc_vtable = std.mem.Allocator.VTable{
    alloc: MimallocArena.global_vtable_alloc,
    resize: MimallocArena.global_vtable_resize,
    remap: MimallocArena.global_vtable_remap,
    free: MimallocArena.vtable_free,
};
