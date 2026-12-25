// Source: bun-v1.5.0 src/runtime/bin_entry/bti.rs | Eco: bun-only

//! Maps this executable's code with `PROT_BTI`. The ELF note that asks the loader to do so would also cover the code
//! without BTI that `src/bti.lds` sets apart.

const HWCAP2_BTI: c_ulong = 1 << 17;
const AT_BASE: c_ulong = 7;
const AT_HWCAP2: c_ulong = 26;

const PROT_READ: c_int = 0x1;
const PROT_EXEC: c_int = 0x4;
const PROT_BTI: c_int = 0x10;
const PROTECTION: c_int = PROT_READ | PROT_EXEC | PROT_BTI;

const PT_LOAD: u32 = 1;
const PF_X: u32 = 1;

const O_RDONLY: i32 = 0;
const O_CLOEXEC: i32 = 0x80000;
const MAP_PRIVATE: c_int = 0x02;
const MAP_FIXED: c_int = 0x10;

@c pub struct ElfPhdr {
    p_type: u32,
    p_flags: u32,
    p_offset: u64,
    p_vaddr: u64,
    p_paddr: u64,
    p_filesz: u64,
    p_memsz: u64,
    p_align: u64,
}

@c pub struct OwnModule {
    base_address: usize = 0,
    headers_ptr: ([*]const ElfPhdr!)? = null,
    headers_len: usize = 0,
}

pub struct AddressRange {
    start: usize = 0,
    end: usize = 0,

    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    fn len(): usize {
        if (_.start >= _.end) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// RAII file descriptor guard matching `bun_sys::CloseOnDrop`.
pub struct CloseOnDrop {
    fd: i32 = -1,

    static fn fromFd(fd: i32): CloseOnDrop {
        return CloseOnDrop{ fd: fd };
    }

    fn raw(): i32 {
        return _.fd;
    }

    ~init() {
        if (_.fd >= 0) {
            unsafe {
                Bun__sys__closeFd(_.fd);
            }
            _.fd = -1;
        }
    }
}

pub @c {
    fn getauxval(kind: c_ulong): c_ulong;
    fn mprotect(addr: *!?, len: usize, prot: c_int): c_int;
    fn Bun__bti__jscTextEnd(): usize;
    fn Bun__sys__elfFindOwnModule(out_module: *OwnModule!): bool;
    fn Bun__alloc__pageSize(): usize;
    fn Bun__sys__open(path: [*:0]const u8!, flags: i32, mode: u32): i32;
    fn Bun__sys__closeFd(fd: i32);
    fn Bun__sys__mmap(
        addr: *!?,
        len: usize,
        prot: c_int,
        flags: c_int,
        fd: i32,
        offset: i64,
    ): *!?;
}

fn nextMultipleOf(value: usize, multiple: usize): usize {
    if (multiple == 0) {
        return value;
    }
    const rem = value % multiple;
    if (rem == 0) {
        return value;
    }
    return value + (multiple - rem);
}

pub fn enable() {
    // SAFETY: the call takes and returns integers only.
    const hwcap2 = unsafe { getauxval(AT_HWCAP2) };
    if ((hwcap2 & HWCAP2_BTI) == 0) {
        return;
    }

    let module = OwnModule{};
    const found = unsafe { Bun__sys__elfFindOwnModule(&module) };
    if (!found || module.headers_ptr == null || module.headers_len == 0) {
        return;
    }

    const page_size = unsafe { Bun__alloc__pageSize() };
    if (page_size == 0) {
        return;
    }
    const bti_text_end = unsafe { Bun__bti__jscTextEnd() };
    const headers_ptr = module.headers_ptr.?;

    let i: usize = 0;
    while (i < module.headers_len) : (i += 1) {
        const header = unsafe { headers_ptr[i] };
        if (header.p_type != PT_LOAD || (header.p_flags & PF_X) == 0) {
            continue;
        }
        const start = module.base_address + (header.p_vaddr as usize);
        const raw_end = start + (header.p_memsz as usize);
        const aligned_end = nextMultipleOf(raw_end, page_size);
        const offset_in_page = start % page_size;
        const page_start = start - offset_in_page;
        const page_end = if (aligned_end < bti_text_end) aligned_end else bti_text_end;
        const pages = AddressRange{ start: page_start, end: page_end };
        if (pages.isEmpty()) {
            continue;
        }

        // SAFETY: the pages stay readable and executable.
        const rc = unsafe { mprotect(pages.start as *!?, pages.len(), PROTECTION) };
        if (rc != 0) {
            remapFromExecutable(pages, (header.p_offset as usize) - offset_in_page);
        }
    }
}

/// The children of a hardened compiled program inherit a seccomp filter that refuses `mprotect()` with `PROT_EXEC`.
fn remapFromExecutable(pages: AddressRange, file_offset: usize) {
    // In `ld.so ./bun`, `/proc/self/exe` is the loader.
    // SAFETY: the call takes and returns integers only.
    const at_base = unsafe { getauxval(AT_BASE) };
    if (at_base == 0) {
        return;
    }

    const exe_path: cstr = "/proc/self/exe";
    const fd = unsafe { Bun__sys__open(exe_path, O_RDONLY | O_CLOEXEC, 0) };
    if (fd < 0) {
        return;
    }
    const file = CloseOnDrop.fromFd(fd);

    const flags = MAP_PRIVATE | MAP_FIXED;
    // SAFETY: the same bytes replace what is mapped there.
    unsafe {
        * = Bun__sys__mmap(
            pages.start as *!?,
            pages.len(),
            PROTECTION,
            flags,
            file.raw(),
            file_offset as i64,
        );
    }
}
