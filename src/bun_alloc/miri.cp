// Source: bun-v1.5.0 src/bun_alloc/miri.rs
//! Stands in for `bun_malloc` under Miri / debug instrumentation, tracking per-heap allocations.
import std from "std";
import bun from "bun";

pub const MI_MAX_ALIGN_SIZE: usize = 16;

/// A heap's record of a block. Null and 0 once the block is freed.
struct Slot {
    block: std.atomic.Value(*!?),
    size: std.atomic.Value(usize),
}

/// In front of every block and in its allocation.
struct Header {
    total_size: usize,
    align_val: usize,
    offset: usize,
    /// Null in the main heap.
    slot: (*Slot!)?,
}

/// Owned growable slot pointer list with deterministic RAII cleanup.
struct SlotList {
    ptr: [*]*Slot! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SlotList {
        return SlotList{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn slice(): []const *Slot! {
        if (_.len_val == 0) {
            let empty: [0]*Slot! = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, item: *Slot!) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const buf = bun.handleOom(bun.default_allocator.alloc(*Slot!, new_cap));
                    _.ptr = buf.ptr;
                    _.cap_val = buf.len;
                } else {
                    const old = _.ptr[0.._.cap_val];
                    const buf = bun.handleOom(bun.default_allocator.realloc(old, new_cap));
                    _.ptr = buf.ptr;
                    _.cap_val = buf.len;
                }
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Has no lock, which would hide its callers' data races.
pub struct Heap {
    slots: SlotList = SlotList.init(),

    ~init() {
        for (slot of _.slots.slice()) {
            unsafe {
                miFree(slot.block.load(.monotonic));
                bun.default_allocator.destroy(slot);
            }
        }
        _.slots.~init();
    }
}

let main_heap = Heap{};

pub fn miHeapMain(): *Heap! {
    return unsafe { &main_heap };
}

pub fn miHeapNew(): (*Heap!)? {
    const h = unsafe { bun.default_allocator.create(Heap) } catch return null;
    unsafe { h.* = Heap{}; }
    return h;
}

pub fn miHeapDestroy(heap: *Heap!) {
    let mut_heap = heap;
    unsafe {
        mut_heap.~init();
        bun.default_allocator.destroy(mut_heap);
    }
}

/// 0 for the main heap.
pub fn miHeapAllocatedBytes(heap: *const Heap!): usize {
    let total: usize = 0;
    unsafe {
        for (slot of heap.slots.slice()) {
            total += slot.size.load(.monotonic);
        }
    }
    return total;
}

fn alignUp(value: usize, align_val: usize): usize {
    return (value + align_val - 1) & ~(align_val - 1);
}

pub fn miHeapMallocAutoAlign(heap: *Heap!, size: usize, align_in: usize): *!? {
    const align_val = @max(align_in, MI_MAX_ALIGN_SIZE);
    const offset = alignUp(@sizeOf(Header), align_val);
    const total = offset +| size;
    if (total > (@as(usize, 1) << 32)) return null;
    const alloc_total = total + align_val;
    unsafe {
        const raw = bun.default_allocator.alloc(u8, alloc_total) catch return null;
        const raw_addr = @intFromPtr(raw.ptr);
        const aligned_addr = alignUp(raw_addr + offset, align_val);
        const actual_offset = aligned_addr - raw_addr;
        const block: *! = @ptrFromInt(aligned_addr);
        let slot: (*Slot!)? = null;
        if (heap != miHeapMain()) {
            const s = bun.handleOom(bun.default_allocator.create(Slot));
            s.* = Slot{
                block: std.atomic.Value(*!?).init(block),
                size: std.atomic.Value(usize).init(size),
            };
            heap.slots.push(s);
            slot = s;
        }
        const hdr_ptr: *Header! = @ptrFromInt(aligned_addr - @sizeOf(Header));
        hdr_ptr.* = Header{
            total_size: alloc_total,
            align_val: align_val,
            offset: actual_offset,
            slot: slot,
        };
        return block;
    }
}

pub fn miHeapZallocAligned(heap: *Heap!, size: usize, align_val: usize): *!? {
    const block = miHeapMallocAutoAlign(heap, size, align_val);
    if (b := block) {
        if (size > 0) {
            unsafe {
                const bytes: [*]u8! = @ptrCast(b);
                @memset(bytes[0..size], 0);
            }
        }
    }
    return block;
}

pub fn miHeapReallocAligned(heap: *Heap!, p: *!?, size: usize, align_val: usize): *!? {
    const block = miHeapMallocAutoAlign(heap, size, align_val);
    if (old_p := p) {
        if (new_p := block) {
            const copy_len = @min(miUsableSize(old_p), size);
            if (copy_len > 0) {
                unsafe {
                    const src: [*]const u8! = @ptrCast(old_p);
                    const dst: [*]u8! = @ptrCast(new_p);
                    @memcpy(dst[0..copy_len], src[0..copy_len]);
                }
            }
            miFree(old_p);
        }
    }
    return block;
}

fn headerOf(p: *!?): Header? {
    const ptr = p ?? return null;
    unsafe {
        const addr = @intFromPtr(ptr);
        const hdr_ptr: *const Header! = @ptrFromInt(addr - @sizeOf(Header));
        return hdr_ptr.*;
    }
}

pub fn miFree(p: *!?) {
    if (hdr := headerOf(p)) {
        unsafe {
            if (s := hdr.slot) {
                s.block.store(null, .monotonic);
                s.size.store(0, .monotonic);
            }
            const base_addr = @intFromPtr(p.?) - hdr.offset;
            const base_ptr: [*]u8! = @ptrFromInt(base_addr);
            bun.default_allocator.free(base_ptr[0..hdr.total_size]);
        }
    }
}

pub fn miUsableSize(p: *!?): usize {
    if (hdr := headerOf(p)) {
        return hdr.total_size - hdr.offset;
    }
    return 0;
}

pub fn miFreeSizeAligned(p: *!?, size: usize, align_val: usize) {
    if (ptr := p) {
        const addr = unsafe { @intFromPtr(ptr) };
        std.debug.assert(size <= miUsableSize(p) && (addr % align_val) == 0);
    }
    miFree(p);
}

pub fn miMalloc(size: usize): *!? { return miMallocAutoAlign(size, 1); }
pub fn miMallocAutoAlign(size: usize, align_val: usize): *!? { return miHeapMallocAutoAlign(miHeapMain(), size, align_val); }
pub fn miZallocAligned(size: usize, align_val: usize): *!? { return miHeapZallocAligned(miHeapMain(), size, align_val); }
pub fn miRealloc(p: *!?, size: usize): *!? { return miReallocAligned(p, size, 1); }
pub fn miReallocAligned(p: *!?, size: usize, align_val: usize): *!? { return miHeapReallocAligned(miHeapMain(), p, size, align_val); }
pub fn miExpand(_: *!?, _: usize): *!? { return null; }
pub fn miIsInHeapRegion(_: *!?): bool { return true; }
