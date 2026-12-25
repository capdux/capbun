// Source: bun-v1.5.0 src/options_types/trim.rs
//! Options describing which removable features and locales to trim from an executable.

import std from "std";
import bun from "bun";

/// Placeholder feature identifier types matching `bun_removable_features` until that crate is migrated.
pub type Feature = u16;
pub type TrimFeature = u16;
pub type FeatureSet = u128;
/// Heap-owned byte slice with deterministic RAII deallocation (equivalent to Rust `Box<[u8]>`).
pub struct OwnedBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,

    static fn fromSlice(bytes: []const u8): OwnedBytes {
        if (bytes.len == 0) return OwnedBytes{ ptr: undefined, len_val: 0 };
        const buf = unsafe { bun.handleOom(bun.default_allocator.alloc(u8, bytes.len)) };
        @memcpy(buf, bytes);
        return OwnedBytes{ ptr: buf.ptr, len_val: buf.len };
    }

    fn asSlice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }
    ~init() {
        if (_.len_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.len_val]); } _.len_val = 0; }
    }
}

/// Owned dynamic list of copyable feature IDs with deterministic RAII cleanup.
pub struct FeatureList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): FeatureList<T> { return FeatureList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap)) else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = buf.ptr; _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; }
    }
}

/// Owned list of heap-allocated locale byte slices (equivalent to Rust `Vec<Box<[u8]>>`).
pub struct LocaleList {
    ptr: [*]OwnedBytes! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): LocaleList { return LocaleList{ ptr: undefined, len_val: 0, cap_val: 0 }; }

    fn push(*_, move item: OwnedBytes) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(OwnedBytes, new_cap)) else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
                _.ptr = buf.ptr; _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].~init(); } }
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.cap_val = 0; _.len_val = 0;
        }
    }
}

pub struct TrimRequest {
    removes_unused: bool = false,
    allow: FeatureList<TrimFeature>,
    remove: FeatureList<TrimFeature>,
    remove_internal: FeatureList<Feature>,
    locales: LocaleList? = null,
    logs: bool = false,
    /// The result is what other executables are built on: it keeps all that a program can ask for, and can be trimmed again.
    is_template: bool = false,

    static fn initDefault(): TrimRequest {
        return TrimRequest{ removes_unused: false, allow: FeatureList<TrimFeature>.init(), remove: FeatureList<TrimFeature>.init(), remove_internal: FeatureList<Feature>.init(), locales: null, logs: false, is_template: false };
    }
    fn isEnabled(): bool {
        return _.removes_unused || !_.remove.isEmpty() || !_.remove_internal.isEmpty() || _.locales != null || _.is_template;
    }
}
