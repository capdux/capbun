// Source: bun-v1.5.0 src/global_allocator/lib.rs | Eco: standalone
//! Makes `bun_malloc` the allocator of a program: Bun, and JavaScriptCore's programs.

import builtin from "builtin";
pub import c_library from "./c_library.cp";
pub import sorted from "./sorted.cp";

type Pointer = *!?;

pub enum AllocatorKind: u8 {
    sorted_domains,
    global_mimalloc,
    system_asan,

    fn usesDomains(): bool { return _ == .sorted_domains; }
    fn usesSystem(): bool { return _ == .system_asan; }
}

pub const active_allocator: AllocatorKind = .sorted_domains;

@c {
    fn Bun__outOfMemory(): noreturn;
    fn mi_malloc(size: usize): Pointer;
    fn mi_malloc_aligned(size: usize, alignment: usize): Pointer;
    fn mi_patient_malloc(size: usize): Pointer;
    fn mi_patient_malloc_aligned(size: usize, alignment: usize): Pointer;
}

/// Allocator shim tripwire symbol matching rustc's allocator shim contract.
pub export fn __rust_no_alloc_shim_is_unstable_v2() {}

pub fn orCrash(block: Pointer): Pointer {
    if (block == null) return unsafe { Bun__outOfMemory() };
    return block;
}

pub fn newSlowly(size: usize): Pointer {
    const block: Pointer = if (builtin.os.tag == .windows)
        unsafe { mi_patient_malloc(size) }
    else
        unsafe { mi_malloc(size) };
    return orCrash(block);
}

fn mallocOrElse(size: usize, slow: *const fn (usize) Pointer): Pointer {
    const p = unsafe { mi_malloc(size) };
    if (p != null) return p;
    return slow(size);
}

pub export fn mi_new(size: usize): Pointer { return mallocOrElse(size, newSlowly); }
pub export fn mi_new_nothrow(size: usize): Pointer { return unsafe { mi_malloc(size) }; }
pub export fn mi_new_aligned(size: usize, alignment: usize): Pointer { return orCrash(unsafe { mi_patient_malloc_aligned(size, alignment) }); }
pub export fn mi_new_aligned_nothrow(size: usize, alignment: usize): Pointer { return unsafe { mi_malloc_aligned(size, alignment) }; }

/// Owned allocation guard providing Safe CP RAII over global_allocator blocks.
pub struct OwnedBlock {
    ptr: Pointer,
    size: usize,
    alignment: usize,

    static fn alloc(size: usize, alignment: usize): OwnedBlock {
        const s = sorted.Sorted.init();
        const p = s.alloc(sorted.Layout.fromSizeAlign(size, alignment));
        return OwnedBlock{ ptr: unsafe { @ptrCast(p) }, size: size, alignment: alignment };
    }

    fn isNull(): bool { return _.ptr == null; }

    fn takeRaw(*_): Pointer {
        const p = _.ptr;
        _.ptr = null;
        return p;
    }

    ~init() {
        if (_.ptr != null) {
            const s = sorted.Sorted.init();
            s.dealloc(unsafe { @ptrCast(_.ptr) }, sorted.Layout.fromSizeAlign(_.size, _.alignment));
            _.ptr = null;
        }
    }
}
