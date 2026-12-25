// Source: bun-v1.5.0 src/jsc/JSMap.rs | Eco: bun-only
/// Opaque type for working with JavaScript `Map` objects.
@opaque pub struct JSMap {
    pub const create = bun.cpp.JSC__JSMap__create;
    pub const set = bun.cpp.JSC__JSMap__set;

    /// Retrieve a value from this JS Map object.
    ///
    /// Note this shares semantics with the JS `Map.prototype.get` method, and
    /// will return .js_undefined if a value is not found.
    pub const get = bun.cpp.JSC__JSMap__get;

    /// Test whether this JS Map object has a given key.
    pub const has = bun.cpp.JSC__JSMap__has;

    /// Attempt to remove a key from this JS Map object.
    pub const remove = bun.cpp.JSC__JSMap__remove;

    /// Clear all entries from this JS Map object.
    pub const clear = bun.cpp.JSC__JSMap__clear;

    /// Retrieve the number of entries in this JS Map object.
    pub const size = bun.cpp.JSC__JSMap__size;

    /// Attempt to convert a `JSValue` to a `*JSMap`.
    ///
    /// Returns `null` if the value is not a Map.
    static fn fromJS(value: JSValue): (*JSMap)? {
        if (value.jsTypeLoose() == .Map) {
            return bun.cast(*JSMap, value.asEncoded().asPtr.?);
        }

        return null;
    }
}

@c {
    fn JSC__JSSet__create(global: *jsc.JSGlobalObject): *JSSet;
    fn JSC__JSMap__tryCopy(map: *const JSMap, global: *jsc.JSGlobalObject): (*JSMap)?;
    fn JSC__JSSet__tryCopy(set: *const JSSet, global: *jsc.JSGlobalObject): (*JSSet)?;
    fn JSC__JSMap__entries(map: *const JSMap, global: *jsc.JSGlobalObject): *JSMapOrSetIterator;
    fn JSC__JSMap__keys(map: *const JSMap, global: *jsc.JSGlobalObject): *JSMapOrSetIterator;
    fn JSC__JSMap__values(map: *const JSMap, global: *jsc.JSGlobalObject): *JSMapOrSetIterator;
    fn JSC__JSSet__keys(set: *const JSSet, global: *jsc.JSGlobalObject): *JSMapOrSetIterator;
}

/// Opaque type for working with JavaScript `Set` objects.
@opaque pub struct JSSet {
    static fn create(global: *jsc.JSGlobalObject): *JSSet {
        return JSC__JSSet__create(global);
    }

    fn tryCopy(global: *jsc.JSGlobalObject): (*JSSet)? {
        return JSC__JSSet__tryCopy(_, global);
    }

    fn keys(global: *jsc.JSGlobalObject): *JSMapOrSetIterator {
        return JSC__JSSet__keys(_, global);
    }
}

/// A `JSC::JSMapIterator` or a `JSC::JSSetIterator`.
@opaque pub struct JSMapOrSetIterator {}

import bun from "bun";

const jsc = bun.jsc;
const JSValue = jsc.JSValue;
