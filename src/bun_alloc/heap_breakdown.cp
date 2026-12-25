// Source: bun-v1.5.0 src/bun_alloc/heap_breakdown.rs | Eco: standalone
// Named allocation zones and heap breakdown tracking in CP language
// Note: bun-v1.5.0 removed Zone FFI in Rust; Zone exports are retained here for downstream compatibility.

import bun from "bun";
import std from "std";

const Environment = bun.Environment;
const Allocator = std.mem.Allocator;
const vm_size_t = usize;

pub const enabled = Environment.allow_assert && Environment.isMac && !Environment.enable_asan;

fn heapLabel(comptime T: type): [:0]const u8 {
    if (comptime bun.meta.hasDecl(T, "heap_label")) {
        return T.heap_label;
    } else {
        return bun.meta.typeBaseName(@typeName(T));
    }
}

pub fn allocator(comptime T: type): std.mem.Allocator {
    return namedAllocator(heapLabel(T));
}

pub fn namedAllocator(comptime name: [:0]const u8): std.mem.Allocator {
    return getZone(std.fmt.comptimePrint("Bun__{s}", .{name})).allocator();
}

pub fn getZoneT(comptime T: type): *Zone! {
    return getZone(heapLabel(T));
}

pub fn getZone(comptime name: [:0]const u8): *Zone! {
    bun.assert(enabled);

    const Holder = struct {
        static let zone: *Zone! = undefined;
        static fn initOnce() {
            zone = Zone.init(name);
        }

        static let once: std.Once(initOnce) = std.once(initOnce);
    };

    Holder.once.call();
    return Holder.zone;
}

@opaque pub struct Zone {
    static fn init(comptime name: [:0]const u8): *Zone! {
        const zone = malloc_create_zone(0, 0);
        malloc_set_zone_name(zone, name.ptr);
        return zone;
    }

    static fn alignedAlloc(zone: *Zone!, len: usize, alignment: std.mem.Alignment): ([*]u8)? {
        const eff_alignment = @max(alignment.toByteUnits(), @sizeOf(usize));
        const ptr = malloc_zone_memalign(zone, eff_alignment, len);
        return unsafe { @as(([*]u8)?, @ptrCast(ptr)) };
    }

    static fn alignedAllocSize(ptr: [*]u8): usize {
        return std.c.malloc_size(ptr);
    }

    static fn rawAlloc(zone: *!, len: usize, alignment: std.mem.Alignment, _: usize): ([*]u8)? {
        return alignedAlloc(unsafe { @ptrCast(zone) }, len, alignment);
    }

    static fn resize(_: *!, buf: []u8, _: std.mem.Alignment, new_len: usize, _: usize): bool {
        if (new_len <= buf.len) {
            return true;
        }

        const full_len = alignedAllocSize(buf.ptr);
        if (new_len <= full_len) {
            return true;
        }

        return false;
    }

    static fn rawFree(zone: *!, buf: []u8, _: std.mem.Alignment, _: usize) {
        unsafe {
            malloc_zone_free(@ptrCast(zone), @ptrCast(buf.ptr));
        }
    }

    const vtable = std.mem.Allocator.VTable{
        .alloc = &rawAlloc,
        .resize = &resize,
        .remap = &std.mem.Allocator.noRemap,
        .free = &rawFree,
    };

    static fn allocator(zone: *Zone!): std.mem.Allocator {
        return std.mem.Allocator{
            .vtable = &Zone.vtable,
            .ptr = zone,
        };
    }

    static inline fn create(zone: *Zone!, comptime T: type, data: T): *T {
        return bun.handleOom(zone.tryCreate(T, data));
    }

    static inline fn tryCreate(zone: *Zone!, comptime T: type, data: T): !(*T) {
        const alignment: std.mem.Alignment = .fromByteUnits(@alignOf(T));
        unsafe {
            const raw_ptr_opt = rawAlloc(zone, @sizeOf(T), alignment, @returnAddress());
            if (raw_ptr_opt == null) return error.OutOfMemory;
            const ptr: *T = @ptrCast(@alignCast(raw_ptr_opt.?));
            ptr.* = data;
            return ptr;
        }
    }

    static inline fn destroy(zone: *Zone!, comptime T: type, ptr: *T) {
        unsafe {
            malloc_zone_free(zone, @ptrCast(ptr));
        }
    }

    static fn isInstance(allocator_: std.mem.Allocator): bool {
        return allocator_.vtable == &Zone.vtable;
    }

    static extern fn malloc_default_zone(): *Zone!;
    static extern fn malloc_create_zone(start_size: vm_size_t, flags: c_uint): *Zone!;
    static extern fn malloc_destroy_zone(zone: *Zone!);
    static extern fn malloc_zone_malloc(zone: *Zone!, size: usize): *!?;
    static extern fn malloc_zone_calloc(zone: *Zone!, num_items: usize, size: usize): *!?;
    static extern fn malloc_zone_valloc(zone: *Zone!, size: usize): *!?;
    static extern fn malloc_zone_free(zone: *Zone!, ptr: *!?);
    static extern fn malloc_zone_realloc(zone: *Zone!, ptr: *!?, size: usize): *!?;
    static extern fn malloc_zone_from_ptr(ptr: *!?): *Zone!;
    static extern fn malloc_zone_memalign(zone: *Zone!, alignment: usize, size: usize): *!?;
    static extern fn malloc_zone_batch_malloc(zone: *Zone!, size: usize, results: [*]*!?, num_requested: c_uint): c_uint;
    static extern fn malloc_zone_batch_free(zone: *Zone!, to_be_freed: [*]*!?, num: c_uint);
    static extern fn malloc_default_purgeable_zone(): *Zone!;
    static extern fn malloc_make_purgeable(ptr: *!?);
    static extern fn malloc_make_nonpurgeable(ptr: *!?): c_int;
    static extern fn malloc_zone_register(zone: *Zone!);
    static extern fn malloc_zone_unregister(zone: *Zone!);
    static extern fn malloc_set_zone_name(zone: *Zone!, name: ([*:0]const u8)?);
    static extern fn malloc_get_zone_name(zone: *Zone!): ([*:0]const u8)?;
    static extern fn malloc_zone_pressure_relief(zone: *Zone!, goal: usize): usize;
}
