// Source: bun-v1.5.0 src/sema/check/aot/alias_mentions.rs | Eco: standalone

pub type FileId = u32;
pub type TypeNodeId = u32;

const NODES_PER_WORD: usize = 32;
const IS_KNOWN: u64 = 1;
const IS_KNOWN_TO_MENTION: u64 = 3;

struct BitPosition {
    word: usize,
    shift: u6,
}

struct FileWordSlot {
    ptr: ([*]u64!)? = null,
    len: usize = 0,
}

pub struct AliasMentions {
    files: ([*]FileWordSlot!)? = null,
    file_count: usize = 0,

    static fn init(file_count: usize): AliasMentions {
        if (file_count == 0) return AliasMentions{};
        let mem = unsafe { std.heap.c_allocator.alloc(FileWordSlot, file_count) catch @panic("OOM") };
        let i: usize = 0;
        while (i < file_count) : (i += 1) {
            mem[i] = FileWordSlot{};
        }
        return AliasMentions{ files: mem.ptr, file_count: file_count };
    }

    ~init() {
        if (slots := _.files) {
            let i: usize = 0;
            while (i < _.file_count) : (i += 1) {
                unsafe {
                    if (wptr := slots[i].ptr) {
                        std.heap.c_allocator.free(wptr[0..slots[i].len]);
                        slots[i].ptr = null;
                        slots[i].len = 0;
                    }
                }
            }
            unsafe { std.heap.c_allocator.free(slots[0.._.file_count]); }
            _.files = null;
            _.file_count = 0;
        }
    }

    static fn bit_position(node: TypeNodeId): BitPosition {
        const idx: usize = @intCast(node);
        return BitPosition{
            word: idx / NODES_PER_WORD,
            shift: @intCast((idx % NODES_PER_WORD) * 2),
        };
    }

    fn get(file: FileId, node: TypeNodeId): bool? {
        const fidx: usize = @intCast(file);
        if (fidx >= _.file_count) return null;
        if (slots := _.files) {
            const slot = unsafe { slots[fidx] };
            const pos = AliasMentions.bit_position(node);
            if (pos.word >= slot.len) return null;
            if (wptr := slot.ptr) {
                const raw = unsafe { @atomicLoad(u64, &wptr[pos.word], .monotonic) };
                const known = (raw >> pos.shift) & IS_KNOWN_TO_MENTION;
                if (known == 0) return null;
                return known == IS_KNOWN_TO_MENTION;
            }
        }
        return null;
    }

    fn note(*_, file: FileId, node: TypeNodeId, node_count: usize, mentions_alias: bool) {
        const fidx: usize = @intCast(file);
        if (fidx >= _.file_count) return;
        if (slots := _.files) {
            let slot_ptr: *FileWordSlot! = unsafe { &slots[fidx] };
            if (unsafe { slot_ptr.ptr } == null) {
                const word_count = (node_count + NODES_PER_WORD - 1) / NODES_PER_WORD;
                if (word_count == 0) return;
                let mem = unsafe { std.heap.c_allocator.alloc(u64, word_count) catch @panic("OOM") };
                let i: usize = 0;
                while (i < word_count) : (i += 1) {
                    mem[i] = 0;
                }
                unsafe {
                    slot_ptr.ptr = mem.ptr;
                    slot_ptr.len = word_count;
                }
            }
            const pos = AliasMentions.bit_position(node);
            const wlen = unsafe { slot_ptr.len };
            if (pos.word >= wlen) return;
            const opt_wptr = unsafe { slot_ptr.ptr };
            if (wptr := opt_wptr) {
                const known: u64 = if (mentions_alias) IS_KNOWN_TO_MENTION else IS_KNOWN;
                unsafe { * = @atomicRmw(u64, &wptr[pos.word], .Or, known << pos.shift, .monotonic); }
            }
        }
    }
}
