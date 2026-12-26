// Source: bun-v1.5.0 src/ptr/weak_ptr.rs | Eco: standalone
import bun from "bun";
export { bun };

/// Bit layout (matches bun-v1.5.0 `WeakPtrData`):
///   bits 0..=30 -> reference_count (saturating at `REF_MASK` so it never overflows)
///   bit  31     -> finalized
pub @packed(u32) struct WeakPtrData {
    reference_count: u31;
    finalized: bool;

    const REF_MASK: u31 = 0x7FFF_FFFF;
    const FINALIZED_BIT: u32 = 0x8000_0000;

    static fn initEmpty(): WeakPtrData {
        return WeakPtrData{
            reference_count: 0,
            finalized: false,
        };
    }

    pub const empty: WeakPtrData = initEmpty();
    const EMPTY: WeakPtrData = initEmpty();

    fn referenceCount(): u32 {
        return @as(u32, _.reference_count);
    }

    fn isFinalized(): bool {
        return _.finalized;
    }

    /// A count that has reached `REF_MASK` stays saturated, so the allocation leaks
    /// rather than wrapping around to a use-after-free (bun-v1.5.0).
    fn retain(*_) {
        if (_.reference_count != REF_MASK) {
            _.reference_count += 1;
        }
    }

    /// Decrement the weak count (saturated at `REF_MASK`) and report whether the
    /// allocation is now finalized with zero remaining weak refs (caller must free).
    fn release(*_): bool {
        if (_.reference_count != REF_MASK) {
            _.reference_count -= 1;
        }
        return _.finalized && _.reference_count == 0;
    }

    fn onFinalize(*_): bool {
        bun.debugAssert(!_.finalized);
        _.finalized = true;
        return _.reference_count == 0;
    }
}

/// Finalize a heap-allocated `T` that embeds `WeakPtrData` in `data_field` (bun-v1.5.0 `destroy`).
/// Only frees the allocation immediately when no `WeakPtr`s remain; otherwise the last
/// `WeakPtr` release frees it.
pub fn destroyWeak(comptime T: type, comptime data_field: []const u8, ptr: *T!) {
    let weak_data = *@field(ptr, data_field);
    if (weak_data.onFinalize()) {
        unsafe { bun.destroy(ptr); }
    }
}

/// Allow a type to be weakly referenced. This keeps a reference count of how
/// many weak-references exist, so that when the object is destroyed, the inner
/// contents can be freed, but the object itself is not destroyed until all
/// `WeakPtr`s are released. Even if the allocation is present, `WeakPtr(T).get`
/// will return null after the inner contents are freed.
pub fn WeakPtr(comptime T: type, comptime data_field: []const u8): type {
    return struct {
        pub const Data = WeakPtrData;

        raw_ptr: (*T)?,

        static fn initEmpty(): @This() {
            return { raw_ptr: null };
        }

        pub const empty: @This() = initEmpty();
        const EMPTY: @This() = initEmpty();

        static fn initRef(req: *T): @This() {
            let d = data(req);
            bun.debugAssert(!d.finalized);
            d.retain();
            return { raw_ptr: req };
        }

        /// Construct a weak reference from a strong `RefPtr(T)` (bun-v1.5.0 `WeakPtr::new`).
        static fn new(strong: auto): @This() {
            return initRef(strong.data);
        }

        /// Releases the previous weak reference before replacing it (bun-v1.5.0 `WeakPtr::set`).
        fn set(*_, move other: @This()) {
            const prev = _.raw_ptr;
            _.raw_ptr = other.raw_ptr;
            let old = @This(){ raw_ptr: prev };
            old.release();
        }

        fn release(*_) {
            if (value := _.raw_ptr) {
                _.derefInternal(value);
            }
        }

        fn deref(*_) {
            _.release();
        }

        ~init() {
            _.release();
        }

        fn get(*_): (*T)? {
            if (value := _.raw_ptr) {
                if (!data(value).finalized) {
                    return value;
                }

                _.derefInternal(value);
            }
            return null;
        }

        fn derefInternal(*_, value: *T) {
            _.raw_ptr = null;
            let weak_data = data(value);
            if (weak_data.release()) {
                unsafe { bun.destroy(value); }
            }
        }

        static fn data(value: *T): *WeakPtrData {
            return *@field(value, data_field);
        }
    };
}
