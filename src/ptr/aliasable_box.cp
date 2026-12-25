// Source: bun-v1.5.0 src/ptr/aliasable_box.rs
import bun from "bun";

/// A heap-owning box for a value that raw pointers point into:
/// moving a normal `Box` would invalidate aliasing raw pointers, whereas
/// `AliasableBox<T>` holds a stable heap address (`*T!`) valid until `~init()`.
///
/// Ownership & borrowing contract (migrated from Rust `AliasableBox<T>`):
/// - Single unique owner: `~init()` destroys the heap allocation on scope exit.
/// - `intoRaw` / `intoNonNull` / `intoBox` take `*_`, disarm `~init()`, and
///   transfer ownership of the raw allocation to the caller.
/// - `deref()` borrows read-only (`*const T!`); `derefMut(*_)` requires exclusive access.
pub struct AliasableBox<T> {
    /// Non-null heap pointer while owned; `null` only after ownership transfer.
    ptr: (*T!)? = null,

    /// Allocate `value` on the heap and return an owning `AliasableBox<T>`.
    static fn init(value: T): AliasableBox<T> {
        const allocated: *T! = unsafe {
            const p = bun.handleOom(bun.default_allocator.create(T));
            p.* = value;
            p
        };
        return AliasableBox<T>{ ptr: allocated };
    }

    /// Reconstruct an owning `AliasableBox<T>` from a non-null raw pointer.
    /// # Safety: `raw_ptr` came from `bun.default_allocator` and has no other owner.
    static fn fromNonNull(raw_ptr: *T!): AliasableBox<T> {
        return AliasableBox<T>{ ptr: raw_ptr };
    }

    /// Convert an existing heap pointer into `AliasableBox<T>` (mirrors `From<Box<T>>`).
    /// # Safety: same ownership contract as `fromNonNull`.
    static fn fromBox(box_ptr: *T!): AliasableBox<T> {
        return AliasableBox<T>{ ptr: box_ptr };
    }

    /// Consume ownership and return the raw pointer without running `~init()` (`Box::into_raw`).
    fn intoRaw(*_): *T! {
        return _.intoNonNull();
    }

    /// Consume ownership and return the non-null pointer (`ManuallyDrop::new(self).0`).
    fn intoNonNull(*_): *T! {
        bun.debugAssert(_.ptr != null);
        const out_ptr: *T! = _.ptr.?;
        _.ptr = null;
        return out_ptr;
    }

    /// Consume ownership into a raw heap box, invalidating pointers from `asPtr()`.
    fn intoBox(*_): *T! {
        // SAFETY: it came from heap allocation, and `_` was the sole owner.
        return _.intoRaw();
    }

    /// Valid until `_` is dropped or consumed.
    fn asPtr(): *T! {
        bun.debugAssert(_.ptr != null);
        return _.ptr.?;
    }

    /// Valid until `_` is dropped or consumed.
    fn asNonNull(): *T! {
        bun.debugAssert(_.ptr != null);
        return _.ptr.?;
    }

    /// Read-only dereference (mirrors `Deref`).
    fn deref(): *const T! {
        bun.debugAssert(_.ptr != null);
        // SAFETY: live until `_` is dropped.
        return _.ptr.?;
    }

    /// Exclusive mutable dereference (mirrors `DerefMut`).
    /// # Safety: code dereferencing `asPtr()` must not overlap this borrow.
    fn derefMut(*_): *T! {
        bun.debugAssert(_.ptr != null);
        // SAFETY: live until `_` is dropped; caller holds exclusive `*_`.
        return _.ptr.?;
    }

    /// Read a Copy value out of the box.
    fn readCopy(): T {
        bun.debugAssert(_.ptr != null);
        const p: *T! = _.ptr.?;
        return unsafe { p.* };
    }

    /// Overwrite the inner value through exclusive mutable access.
    fn writeValue(*_, value: T) {
        bun.debugAssert(_.ptr != null);
        const p: *T! = _.ptr.?;
        unsafe { p.* = value; }
    }

    /// Deterministic RAII destructor (mirrors `Drop for AliasableBox<T>`).
    ~init() {
        if (raw_p := _.ptr) {
            _.ptr = null;
            // SAFETY: allocated by `bun.default_allocator`, sole owner.
            unsafe { bun.default_allocator.destroy(raw_p); }
        }
    }
}
