// Source: bun-v1.5.0 src/ptr/parent_ref.rs | Eco: standalone
//! `ParentRef<T>` / `ParentRefMut<T>` — non-owning back-pointer from a
//! child/task to its **mortal** owner.
//!
//! # Relationship to `BackRef<T>`
//!
//! `BackRef<T>` is for **immortal** referents (`JSGlobalObject`,
//! `VirtualMachine`, arena AST nodes) — process-lifetime objects that never
//! die. `ParentRef<T>` is for **mortal** parents that can be dropped while a
//! child/task is still in flight.
//!
//! Both project read-only access (`*const T!`) via `get()` / `deref()`.
//! Mutation of parent state goes through interior-mutable fields on `T`
//! (`JsCell`, `Cell`, `Atomic*`, `Mutex`) — never an exclusive mutable borrow.
//! Every normal access carries `SharedReadOnly` provenance.
//!
//! For sites audited to genuinely need exclusive access (e.g. single-threaded
//! event-loop callbacks where no other borrow is live), `ParentRefMut<T>`
//! records write provenance at the type level and exposes `assumeMut()` as an
//! explicit unsafe escape hatch.

/// Non-owning read-only back-pointer from a child/task to its mortal owner.
///
/// Mirrors Rust `#[repr(transparent)] pub struct ParentRef<T, Shared>`:
/// - Single non-null pointer (`*const T!`), so `ParentRef<T>?` is pointer-sized
///   (niche optimization — bit-identical to `?*const T`).
/// - Provenance is `SharedReadOnly`: writes and deallocation through the stored
///   pointer are forbidden; use `ParentRefMut<T>` for write access.
pub struct ParentRef<T> {
    ptr: *const T!,

    /// Construct from a shared borrow of the parent (mirrors `ParentRef::new`).
    /// Provenance is `SharedReadOnly`.
    static fn new(parent: *const T!): ParentRef<T> {
        return ParentRef<T>{ ptr: parent };
    }

    /// Construct from a shared borrow of the parent.
    /// Provenance is `SharedReadOnly`.
    static fn init(parent: *const T!): ParentRef<T> {
        return ParentRef<T>{ ptr: parent };
    }

    /// Wrap a raw const pointer as a read-only mortal back-pointer.
    ///
    /// # Safety
    /// `raw_ptr` must be non-null, aligned, and point to a `T` that remains
    /// live at a stable address for the entire lifetime of every copy.
    static fn fromRaw(raw_ptr: *const T!): ParentRef<T> {
        return ParentRef<T>{ ptr: raw_ptr };
    }

    /// Return the underlying read-only raw pointer.
    fn asConstPtr(): *const T! {
        return _.ptr;
    }

    /// Shared borrow of the parent (mirrors `ParentRef::get`).
    ///
    /// Sound under the `ParentRef` invariant: the pointee outlives the holder
    /// (by construction or by the caller's `fromRaw` contract).
    fn get(): *const T! {
        // SAFETY: ParentRef invariant — pointee outlives every copy of `_`;
        // non-null, aligned, dereferenceable (`SharedReadOnly`).
        return _.ptr;
    }

    /// Dereference alias matching `core::ops::Deref` (`self.get()`).
    fn deref(): *const T! {
        return _.get();
    }

    /// Bitwise copy of this non-owning handle (mirrors `Copy` / `Clone`).
    fn clone(): ParentRef<T> {
        return ParentRef<T>{ ptr: _.ptr };
    }

    /// Pointer-address equality (mirrors `PartialEq` / `core::ptr::addr_eq`).
    fn eql(other: ParentRef<T>): bool {
        return _.addr() == other.addr();
    }

    /// Return the numeric address of the referent (for diagnostics / `Debug`).
    fn addr(): usize {
        return unsafe { @intFromPtr(_.ptr) };
    }
}

/// Non-owning back-pointer with **write provenance** preserved.
///
/// Mirrors Rust `#[repr(transparent)] pub struct ParentRef<T, Mut>`:
/// - Single non-null pointer (`*T!`), so `ParentRefMut<T>?` is pointer-sized
///   (bit-identical to `?*T`, no struct-layout churn).
/// - Only `ParentRefMut<T>` exposes `asMutPtr()` and `assumeMut()`, discharging
///   the write-provenance requirement at the type level.
pub struct ParentRefMut<T> {
    ptr: *T!,

    /// Construct from an exclusive mutable borrow of the parent.
    /// Mirrors `ParentRef::<T, Mut>::from_ref_mut`.
    static fn fromRefMut(parent: *T!): ParentRefMut<T> {
        return ParentRefMut<T>{ ptr: parent };
    }

    /// Wrap a raw `*T!` with **write provenance** preserved.
    ///
    /// This is the constructor for sites that will later call `assumeMut()`:
    /// the pointer must originate from a mutable borrow or heap allocation so
    /// the stored pointer retains permission to write.
    ///
    /// # Safety
    /// `raw_ptr` must be non-null, properly aligned, derived with mutable
    /// provenance, and point to a `T` that remains live and at a stable address
    /// for the entire lifetime of every `ParentRefMut` copied from the result.
    static fn fromRawMut(raw_ptr: *T!): ParentRefMut<T> {
        return ParentRefMut<T>{ ptr: raw_ptr };
    }

    /// Return the raw mutable pointer (mirrors `ParentRef::<T, Mut>::as_mut_ptr`).
    fn asMutPtr(): *T! {
        return _.ptr;
    }

    /// Return the raw const pointer without exposing write access.
    fn asConstPtr(): *const T! {
        return _.ptr;
    }

    /// Shared read-only borrow of the parent (mirrors `ParentRef::get`).
    fn get(): *const T! {
        // SAFETY: ParentRef invariant — pointee outlives every copy of `_`;
        // non-null, aligned, dereferenceable.
        return _.ptr;
    }

    /// Dereference alias matching `core::ops::Deref`.
    fn deref(): *const T! {
        return _.get();
    }

    /// Explicit *unsafe* exclusive borrow, for the handful of sites that
    /// genuinely need mutable access and have audited exclusivity (e.g.
    /// single-threaded event-loop callbacks after all peer borrows retired).
    /// Named `assumeMut` — not `getMut` — so it does not look like a routine
    /// accessor.
    ///
    /// # Safety
    /// Caller guarantees:
    ///   (a) the parent is live for the duration of the borrow,
    ///   (b) **no** other shared or exclusive borrow to the parent overlaps it.
    fn assumeMut(): *T! {
        // SAFETY: caller contract (a)+(b); `ParentRefMut` records write provenance.
        return _.ptr;
    }

    /// Downgrade to a read-only `ParentRef<T>` (`SharedReadOnly` provenance).
    fn asShared(): ParentRef<T> {
        return ParentRef<T>{ ptr: _.ptr };
    }

    /// Bitwise copy of this non-owning handle (mirrors `Copy` / `Clone`).
    fn clone(): ParentRefMut<T> {
        return ParentRefMut<T>{ ptr: _.ptr };
    }

    /// Pointer-address equality (mirrors `PartialEq` / `core::ptr::addr_eq`).
    fn eql(other: ParentRefMut<T>): bool {
        return _.addr() == other.addr();
    }

    /// Return the numeric address of the referent (for diagnostics / `Debug`).
    fn addr(): usize {
        return unsafe { @intFromPtr(_.ptr) };
    }
}
