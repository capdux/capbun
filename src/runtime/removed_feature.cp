// Source: bun-v1.5.0 src/runtime/removed_feature.rs | Eco: bun-only

//! Runtime traps and stand-in instances for features stripped by AOT bundle trimming.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;

pub @c {
    fn Bun__throwForRemovedFeature(global: JSGlobalObject, feature: u16): JSValue;
    fn Bun__createStandInForRemovedInstance(global: JSGlobalObject, constructor: JSValue): JSValue;
}

/// Creates a stand-in instance for a constructor whose backing feature was trimmed out.
pub fn standInForRemovedInstance(global: JSGlobalObject, constructor: JSValue): JSValue {
    return unsafe { Bun__createStandInForRemovedInstance(global, constructor) };
}

/// Throws a JS error reporting that `feature_index` was removed from this binary.
pub fn throwForRemovedFeature(global: JSGlobalObject, feature_index: u16): JSValue {
    return unsafe { Bun__throwForRemovedFeature(global, feature_index) };
}
