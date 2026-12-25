// Source: bun-v1.5.0 src/ptr/intrusive_ptr.rs
import bun from "bun";

/// Owning heap pointer that an intrusive container keeps as a raw address.
/// Mirrors Rust `unsafe trait IntrusivePtr` + `impl<T> IntrusivePtr for Box<T>`:
/// - From `intoRaw` until `fromRaw`, the target stays live at its address and
///   is reached by no other exclusive borrow or `IntrusiveBox`.
/// - `~init()` destroys the allocation unless released via `intoRaw(*_)`.
pub struct IntrusiveBox<T> {
    ptr: (*T!)? = null,

    /// Heap-allocate `value` and return an owning `IntrusiveBox<T>`.
    static fn init(value: T): IntrusiveBox<T> {
        const allocated: *T! = unsafe {
            const p = bun.handleOom(bun.default_allocator.create(T));
            p.* = value;
            p
        };
        return IntrusiveBox<T>{ ptr: allocated };
    }

    /// Reclaim ownership from a raw pointer previously produced by `intoRaw`.
    /// # Safety: `raw_ptr` came from `intoRaw`, and is taken back once.
    static fn fromRaw(raw_ptr: *T!): IntrusiveBox<T> {
        return IntrusiveBox<T>{ ptr: raw_ptr };
    }

    /// Release ownership to an intrusive container and disarm `~init()`.
    fn intoRaw(*_): *T! {
        bun.debugAssert(_.ptr != null);
        const out_ptr: *T! = _.ptr.?;
        _.ptr = null;
        return out_ptr;
    }

    fn asPtr(): *T! {
        bun.debugAssert(_.ptr != null);
        return _.ptr.?;
    }

    fn deref(): *const T! {
        bun.debugAssert(_.ptr != null);
        return _.ptr.?;
    }

    fn derefMut(*_): *T! {
        bun.debugAssert(_.ptr != null);
        return _.ptr.?;
    }

    /// Deterministic RAII destructor: destroys the allocation if still owned.
    ~init() {
        if (raw_p := _.ptr) {
            _.ptr = null;
            // SAFETY: nothing else reaches an owned box at drop time.
            unsafe { bun.default_allocator.destroy(raw_p); }
        }
    }
}

/// Non-owning exclusive pointer: like `&'static mut T`, but the value may be
/// freed before a function taking a `Unique<T>` argument returns.
/// Mirrors Rust `#[repr(transparent)] pub struct Unique<T>` and
/// `unsafe impl<T> IntrusivePtr for Unique<T>`.
pub struct Unique<T> {
    ptr: *T!,

    /// # Safety: the value stays live and in place, and nothing else uses it,
    /// for as long as this `Unique<T>` is used.
    static fn fromRaw(raw_ptr: *T!): Unique<T> {
        return Unique<T>{ ptr: raw_ptr };
    }

    /// Convert an owning `IntrusiveBox<T>` into `Unique<T>` (`From<Box<T>>`).
    static fn fromBox(move owned_box: IntrusiveBox<T>): Unique<T> {
        return Unique<T>{ ptr: owned_box.intoRaw() };
    }

    /// Consume this `Unique<T>` handle and yield its raw address (`IntrusivePtr::into_raw`).
    fn intoRaw(move _): *T! {
        return _.asPtr();
    }

    fn asPtr(): *T! { return _.ptr; }
    fn asConstPtr(): *const T! { return _.ptr; }

    /// Shared borrow of the pointee (`Deref`, sound under `fromRaw` contract).
    fn deref(): *const T! { return _.ptr; }

    /// Exclusive mutable borrow of the pointee (`DerefMut`, exclusive `*_`).
    fn derefMut(*_): *T! { return _.ptr; }

    /// Reborrow as a scoped `UniqueMut<T>` preserving whole-allocation provenance.
    fn reborrow(*_): UniqueMut<T> {
        return UniqueMut<T>{ inner: Unique<T>{ ptr: _.ptr } };
    }
}

/// Like `&mut T`, but preserving the provenance of the whole allocation.
/// Mirrors Rust `#[repr(transparent)] pub struct UniqueMut<'a, T>(Unique<T>, PhantomData<&'a mut T>)`.
pub struct UniqueMut<T> {
    inner: Unique<T>,

    fn asPtr(): *T! { return _.inner.asPtr(); }
    fn asConstPtr(): *const T! { return _.inner.asConstPtr(); }
    fn deref(): *const T! { return _.inner.deref(); }
    fn derefMut(*_): *T! { return _.inner.derefMut(); }
}
