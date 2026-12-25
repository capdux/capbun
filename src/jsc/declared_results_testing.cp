// Source: bun-v1.5.0 src/jsc/declared_results_testing.rs | Eco: bun-only

//! Native code that answers outside the type it declares, on purpose, for `bun:internal-for-testing`.
//! Release `bun run` lets the answer through while an AOT-compiled executable stops.

pub type JsHeap = *!?;
pub type JsLocal = *!?;

/// Returns `value` unchanged despite being declared as returning a JS string.
pub fn declaredAsString(_heap: JsHeap, value: JsLocal): JsLocal {
    return value;
}

/// Reports whether the current build enforces declared return types on native bindings.
pub fn holdsResultsToDeclaredTypes(is_aot_or_debug: bool): bool {
    return is_aot_or_debug;
}
