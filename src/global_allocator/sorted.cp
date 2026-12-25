// Source: bun-v1.5.0 src/global_allocator/sorted.rs | Eco: decouple
// Two heaps for what Bun allocates, each in a domain, told apart by alignment:
// bytes and UTF-16 (< 4) lie apart from whatever can hold a pointer (>= 4).

@opaque pub struct Heap {}

type Pointer = *!?;
type BytePtr = [*]u8!?;
type HeapSlot = std.atomic.Value(*Heap!?);

pub struct Layout {
    size: usize,
    alignment: usize,

    static fn fromSizeAlign(size: usize, alignment: usize): Layout {
        return Layout{ size: size, alignment: alignment };
    }

    fn byteSize(): usize { return _.size; }
    fn byteAlign(): usize { return _.alignment; }
}

const DOMAIN_OF_BYTES: usize = 1;
const DOMAIN_OF_OBJECTS: usize = 8;
const LARGEST_BLOCK_MOVED: usize = 64 << 10;

let BYTES: HeapSlot = HeapSlot.init(null);
let OBJECTS: HeapSlot = HeapSlot.init(null);

// Cross-component link guard with WebKit and Bun C++ domain sorting.
pub export const Bun__rustSortsIntoDomains: u8 = 1;

@c {
    const Bun__webkitSortsIntoDomains: u8;
    fn write(fd: i32, buf: *const void!, count: usize): isize;
    fn _exit(status: i32): noreturn;
    fn mi_heap_new_in_domain(domain: usize): *Heap!?;
    fn mi_heap_make_permanent(h: *Heap!);
    fn mi_heap_malloc_auto_align(h: *Heap!, size: usize, alignment: usize): Pointer;
    fn mi_heap_zalloc_aligned(h: *Heap!, size: usize, alignment: usize): Pointer;
    fn mi_good_size(size: usize): usize;
    fn mi_usable_size(p: Pointer): usize;
    fn mi_free(p: Pointer);
    fn mi_realloc_aligned(p: Pointer, new_size: usize, alignment: usize): Pointer;
}

fn exitWith(message: string): noreturn {
    unsafe {
        * = write(2, message.ptr as *const void!, message.len);
        return _exit(1);
    }
}

fn makeHeap(domain: usize, slot: *HeapSlot): *Heap! {
    // Reference WebKit's domain-sorting symbol so mismatched builds fail to link.
    const webkit_flag = unsafe { @as(*const volatile u8, &Bun__webkitSortsIntoDomains).* };
    * = webkit_flag;
    const created = unsafe { mi_heap_new_in_domain(domain) };
    if (h := created) {
        unsafe { mi_heap_make_permanent(h); }
        if (first := slot.cmpxchgStrong(null, h, .acq_rel, .acquire)) {
            if (existing := first) {
                return existing;
            }
        }
        return h;
    }
    return exitWith("error: no memory for the heaps of Bun's allocator. If there is a limit on address space or data (ulimit -v, ulimit -d), raise it.\n");
}

fn selectHeap(alignment: usize): *Heap! {
    const domain = if (alignment < 4) DOMAIN_OF_BYTES else DOMAIN_OF_OBJECTS;
    const slot: *HeapSlot = if (alignment < 4) &BYTES else &OBJECTS;
    if (h := slot.load(.acquire)) {
        return h;
    }
    return makeHeap(domain, slot);
}

pub struct Sorted {
    static fn init(): Sorted { return Sorted{}; }

    fn alloc(layout: Layout): BytePtr {
        const h = selectHeap(layout.alignment);
        return unsafe { @ptrCast(mi_heap_malloc_auto_align(h, layout.size, layout.alignment)) };
    }

    fn allocZeroed(layout: Layout): BytePtr {
        const h = selectHeap(layout.alignment);
        return unsafe { @ptrCast(mi_heap_zalloc_aligned(h, layout.size, layout.alignment)) };
    }

    fn dealloc(ptr: BytePtr, layout: Layout) {
        * = layout;
        unsafe { mi_free(@ptrCast(ptr)); }
    }

    fn realloc(ptr: BytePtr, layout: Layout, new_size: usize): BytePtr {
        unsafe {
            // mi_realloc leaves a half-full block; move smaller shrinkable blocks to reclaim memory.
            if (layout.size > new_size && layout.size <= LARGEST_BLOCK_MOVED &&
                mi_good_size(new_size) < mi_usable_size(@ptrCast(ptr)))
            {
                const moved = _.alloc(Layout.fromSizeAlign(new_size, layout.alignment));
                if (dst := moved) {
                    if (src := ptr) {
                        @memcpy(dst[0..new_size], src[0..new_size]);
                    }
                    mi_free(@ptrCast(ptr));
                    return moved;
                }
            }
            return @ptrCast(mi_realloc_aligned(@ptrCast(ptr), new_size, layout.alignment));
        }
    }
}
