// Source: bun-v1.5.0 src/bun_core/c_str_list.rs
//! The null-terminated arrays of C strings that `argv` and `envp` are.

import std from "std";
import bun from "bun";

/// A borrowed NUL-terminated C string that is one pointer wide.
/// An optional `CStrRef?` has the same ABI size as a raw `*const u8!` pointer.
pub struct CStrRef {
    ptr: [*:0]const u8!,

    /// Panics unless the last byte is a NUL.
    static fn fromSliceWithNul(bytes: []const u8): CStrRef {
        std.debug.assert(bytes.len > 0 && bytes[bytes.len - 1] == 0);
        return CStrRef{ ptr: unsafe { @ptrCast(bytes.ptr) } };
    }

    /// Borrows a NUL-terminated sentinel slice (`[:0]const u8` / `ZStr`).
    static fn fromCStr(s: [:0]const u8): CStrRef {
        return CStrRef{ ptr: s.ptr };
    }

    /// Borrows a non-null NUL-terminated C pointer (e.g. from `SensitiveCString`).
    static fn fromNonNull(p: [*:0]const u8!): CStrRef {
        return CStrRef{ ptr: p };
    }

    fn asPtr(): [*:0]const u8! { return _.ptr; }

    /// Calls `strlen` to recover the NUL-terminated slice.
    /// SAFETY: `CStrRef` constructors verify or write the trailing NUL, and the bytes
    /// remain borrowed for the lifetime of the owner (`CStringList` or caller).
    fn toCStr(): [:0]const u8 {
        return unsafe { std.mem.span(_.ptr) };
    }
}

type RawConstBytePtr = *const u8!;

comptime {
    std.debug.assert(@sizeOf(CStrRef?) == @sizeOf(RawConstBytePtr));
}

/// Owned dynamic list of optional `CStrRef` entries with deterministic RAII cleanup.
/// Isolates raw allocator operations inside `unsafe {}` and `~init()`.
pub struct CStrRefList {
    ptr: [*](CStrRef?)! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): CStrRefList {
        return CStrRefList{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn withCapacity(initial_cap: usize): CStrRefList {
        let list = CStrRefList.init();
        if (initial_cap > 0) list.ensureCapacity(initial_cap);
        return move list;
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const (CStrRef?) {
        if (_.len_val == 0) {
            let empty: [0](CStrRef?) = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn ensureCapacity(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) new_cap = new_cap * 2;
        unsafe {
            if (_.cap_val == 0) {
                const buf = bun.handleOom(bun.default_allocator.alloc(CStrRef?, new_cap));
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            } else {
                const new_buf = bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = new_buf.ptr;
                _.cap_val = new_buf.len;
            }
        }
    }

    fn push(*_, item: CStrRef?) {
        _.ensureCapacity(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Ends with `null`, which C reads as a null pointer.
pub struct CStrList {
    items: []const (CStrRef?),

    /// Panics unless `items` ends with `null`.
    static fn init(items: []const (CStrRef?)): CStrList {
        std.debug.assert(items.len > 0 && items[items.len - 1] == null);
        return CStrList{ items: items };
    }

    /// Pushes the terminating `null` onto `items` and borrows its slice.
    static fn fromUnterminated(items: *CStrRefList): CStrList {
        items.push(null);
        return CStrList{ items: items.slice() };
    }

    fn first(): CStrRef? { return _.items[0]; }

    /// Returns the borrowed entries without the terminating `null`.
    fn unterminated(): []const (CStrRef?) {
        return _.items[0.._.items.len - 1];
    }

    /// Returns a C-compatible `const char *const *` pointer.
    fn asPtr(): [*]const ([*:0]const u8!)? {
        return unsafe { @ptrCast(_.items.ptr) };
    }
}

/// A `CStrList` that owns its backing string buffer and pointer table.
pub struct CStringList {
    /// Contiguous backing storage for all NUL-terminated strings.
    bytes_ptr: [*]u8! = undefined,
    bytes_cap: usize = 0,
    /// Point into `bytes_ptr`, so they are handed out for a borrow of `_` only.
    items: CStrRefList,

    /// Each string is the concatenation of its `N` parts, followed by a NUL byte.
    static fn fromParts(comptime N: usize, strings: []const [N][]const u8): CStringList {
        let total_bytes: usize = 0;
        for (parts of strings) {
            for (part of parts) total_bytes += part.len;
            total_bytes += 1;
        }
        let backing_ptr: [*]u8! = undefined;
        let backing_cap: usize = 0;
        if (total_bytes > 0) {
            unsafe {
                const buf = bun.handleOom(bun.default_allocator.alloc(u8, total_bytes));
                backing_ptr = buf.ptr;
                backing_cap = buf.len;
            }
        }
        let owned_items = CStrRefList.withCapacity(strings.len + 1);
        let offset: usize = 0;
        for (parts of strings) {
            const start = offset;
            for (part of parts) {
                if (part.len > 0) {
                    unsafe { @memcpy(backing_ptr[offset..offset + part.len], part); }
                    offset += part.len;
                }
            }
            unsafe {
                backing_ptr[offset] = 0;
                const entry_ptr: [*:0]const u8! = @ptrCast(backing_ptr + start);
                owned_items.push(CStrRef{ ptr: entry_ptr });
            }
            offset += 1;
        }
        owned_items.push(null);
        let result = CStringList{
            bytes_ptr: backing_ptr,
            bytes_cap: backing_cap,
            items: move owned_items,
        };
        return move result;
    }

    /// Without the terminating `null`.
    fn unterminated(): []const (CStrRef?) {
        const s = _.items.slice();
        return s[0..s.len - 1];
    }

    fn asList(): CStrList {
        return CStrList{ items: _.items.slice() };
    }

    ~init() {
        _.items.~init();
        if (_.bytes_cap > 0) {
            unsafe { bun.default_allocator.free(_.bytes_ptr[0.._.bytes_cap]); }
            _.bytes_cap = 0;
        }
    }
}
