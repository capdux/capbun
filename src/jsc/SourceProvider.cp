// Source: bun-v1.5.0 src/jsc/SourceProvider.rs | Eco: bun-only
import bun from "bun";

/// Opaque representation of a JavaScript source provider
@opaque pub struct SourceProvider {
    fn deref(*_) {
        bun.cpp.JSC__SourceProvider__deref(_);
    }
}

/// RAII owning handle for a `RefPtr<JSC::SourceProvider>` filled by C++.
pub struct OwnedSourceProvider {
    ptr: *SourceProvider!,

    fn get(): *SourceProvider! {
        return _.ptr;
    }

    ~init() {
        unsafe { _.ptr.deref(); }
    }
}
