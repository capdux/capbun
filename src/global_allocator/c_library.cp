// Source: bun-v1.5.0 src/global_allocator/c_library.rs | Eco: decouple
// On Linux, everything linked into the executable allocates from bun_malloc.
// For macOS, see MimallocOverrideDarwin.cpp.

import mod from "./mod.cp";

type Pointer = *!?;
type CCharPtr = [*]const u8!;
type CCharMutPtr = [*]u8!;

@c {
    fn mi_malloc(size: usize): Pointer;
    fn mi_calloc(count: usize, size: usize): Pointer;
    fn mi_realloc(p: Pointer, size: usize): Pointer;
    fn mi_malloc_aligned(size: usize, alignment: usize): Pointer;
    fn mi_posix_memalign(out: *Pointer!?, alignment: usize, size: usize): i32;
    fn mi_valloc(size: usize): Pointer;
    fn mi_usable_size(p: Pointer): usize;
    fn mi_strdup(text: CCharPtr): CCharMutPtr;
    fn mi_strndup(text: CCharPtr, limit: usize): CCharMutPtr;
    fn mi_free_unless_foreign(p: Pointer);
}

fn mallocOrElse(size: usize, slow: *const fn (usize) Pointer): Pointer {
    const p = unsafe { mi_malloc(size) };
    if (p != null) return p;
    return slow(size);
}

pub export fn malloc(size: usize): Pointer { return unsafe { mi_malloc(size) }; }
pub export fn calloc(count: usize, size: usize): Pointer { return unsafe { mi_calloc(count, size) }; }
pub export fn realloc(p: Pointer, size: usize): Pointer { return unsafe { mi_realloc(p, size) }; }
pub export fn reallocarray(p: Pointer, count: usize, size: usize): Pointer { return unsafe { mi_realloc(p, count *| size) }; }
pub export fn aligned_alloc(alignment: usize, size: usize): Pointer { return unsafe { mi_malloc_aligned(size, alignment) }; }
pub export fn memalign(alignment: usize, size: usize): Pointer { return unsafe { mi_malloc_aligned(size, alignment) }; }
pub export fn posix_memalign(out: *Pointer!?, alignment: usize, size: usize): i32 { return unsafe { mi_posix_memalign(out, alignment, size) }; }
pub export fn valloc(size: usize): Pointer { return unsafe { mi_valloc(size) }; }
pub export fn pvalloc(size: usize): Pointer { return unsafe { mi_valloc(size) }; }
pub export fn malloc_usable_size(p: Pointer): usize { return unsafe { mi_usable_size(p) }; }
pub export fn strdup(text: CCharPtr): CCharMutPtr { return unsafe { mi_strdup(text) }; }
pub export fn strndup(text: CCharPtr, limit: usize): CCharMutPtr { return unsafe { mi_strndup(text, limit) }; }
pub export fn _Znwm(size: usize): Pointer { return mallocOrElse(size, mod.newSlowly); }
pub export fn _Znam(size: usize): Pointer { return mallocOrElse(size, mod.newSlowly); }
pub export fn _ZnwmRKSt9nothrow_t(size: usize, tag: Pointer): Pointer { * = tag; return unsafe { mi_malloc(size) }; }
pub export fn _ZnamRKSt9nothrow_t(size: usize, tag: Pointer): Pointer { * = tag; return unsafe { mi_malloc(size) }; }
pub export fn free(p: Pointer) { unsafe { mi_free_unless_foreign(p); } }
pub export fn _ZdlPv(p: Pointer) { unsafe { mi_free_unless_foreign(p); } }
pub export fn _ZdaPv(p: Pointer) { unsafe { mi_free_unless_foreign(p); } }
pub export fn _ZdlPvm(p: Pointer, sz: usize) { * = sz; unsafe { mi_free_unless_foreign(p); } }
pub export fn _ZdaPvm(p: Pointer, sz: usize) { * = sz; unsafe { mi_free_unless_foreign(p); } }
