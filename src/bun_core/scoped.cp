// Source: bun-v1.5.0 src/bun_core/scoped.rs
//! Changes that last until the end of a scope.

import std from "std";

/// Exclusive mutable guard over `T` whose projected field gets its previous value back on drop.
/// Uses deterministic `~init()` RAII so every exit path (normal return or error) restores the field.
pub struct SetForScope<T, V> {
    target: *T!,
    field_fn: *const fn (target: *T!) *V!,
    saved: V,
    active: bool = true,

    /// Replaces the projected field with `value` and restores the previous value on drop.
    static fn init(target: *T, field_fn: *const fn (target: *T!) *V!, move value: V): SetForScope<T, V> {
        const raw_target: *T! = unsafe { target };
        const field_ptr: *V! = field_fn(raw_target);
        const prev = unsafe { field_ptr.* };
        unsafe {
            field_ptr.* = move value;
        }
        return SetForScope<T, V>{
            target: raw_target,
            field_fn: field_fn,
            saved: prev,
            active: true,
        };
    }

    /// For a field that the scope sets later, or not at all.
    static fn saving(target: *T, field_fn: *const fn (target: *T!) *V!): SetForScope<T, V> {
        const raw_target: *T! = unsafe { target };
        const field_ptr: *V! = field_fn(raw_target);
        const prev = unsafe { field_ptr.* };
        return SetForScope<T, V>{
            target: raw_target,
            field_fn: field_fn,
            saved: prev,
            active: true,
        };
    }

    /// Read-only deref to the guarded target (`Deref`).
    fn deref(): *const T! {
        return _.target;
    }

    /// Exclusive mutable deref to the guarded target (`DerefMut`).
    fn derefMut(*_): *T! {
        return _.target;
    }

    /// Restores the saved field value deterministically on scope exit (`Drop`).
    ~init() {
        if (!_.active) return;
        const field_ptr: *V! = _.field_fn(_.target);
        unsafe {
            const current = field_ptr.*;
            field_ptr.* = _.saved;
            _.saved = current;
        }
        _.active = false;
    }
}

/// Direct field guard without a projector callback: saves `*V` and restores it on drop.
pub struct SetValueForScope<V> {
    slot: *V!,
    saved: V,
    active: bool = true,

    static fn init(slot: *V, move value: V): SetValueForScope<V> {
        const raw_slot: *V! = unsafe { slot };
        const prev = unsafe { raw_slot.* };
        unsafe {
            raw_slot.* = move value;
        }
        return SetValueForScope<V>{
            slot: raw_slot,
            saved: prev,
            active: true,
        };
    }

    static fn saving(slot: *V): SetValueForScope<V> {
        const raw_slot: *V! = unsafe { slot };
        const prev = unsafe { raw_slot.* };
        return SetValueForScope<V>{
            slot: raw_slot,
            saved: prev,
            active: true,
        };
    }

    ~init() {
        if (!_.active) return;
        unsafe {
            const current = _.slot.*;
            _.slot.* = _.saved;
            _.saved = current;
        }
        _.active = false;
    }
}

/// Single-threaded interior-mutable cell matching Rust `core::cell::Cell<T>`.
pub struct Cell<T> {
    value: T,

    static fn init(value: T): Cell<T> {
        return Cell<T>{ value: value };
    }

    fn get(): T {
        return _.value;
    }

    fn set(*_, value: T) {
        _.value = value;
    }

    fn replace(*_, value: T): T {
        const prev = _.value;
        _.value = value;
        return prev;
    }

    /// Sets `value` for the current scope and restores the previous value on drop (`ScopedCell`).
    fn setForScope(*_, value: T): SetOnDrop<T> {
        const prev = _.replace(value);
        return SetOnDrop<T>{
            cell: unsafe { _ },
            value: prev,
            active: true,
        };
    }
}

/// Stores a value in a `Cell<T>` on drop.
pub struct SetOnDrop<T> {
    cell: *Cell(T)!,
    value: T,
    active: bool = true,

    static fn init(cell: *Cell<T>, value: T): SetOnDrop<T> {
        return SetOnDrop<T>{
            cell: unsafe { cell },
            value: value,
            active: true,
        };
    }

    ~init() {
        if (!_.active) return;
        unsafe {
            _.cell.set(_.value);
        }
        _.active = false;
    }
}

/// Raises a boolean `Cell<bool>` to `true` now and resets it to `false` on drop (`ScopedFlag`).
pub fn raiseForScope(flag: *Cell<bool>): SetOnDrop<bool> {
    flag.set(true);
    return SetOnDrop<bool>.init(flag, false);
}
