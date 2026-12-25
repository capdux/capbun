// Source: bun-v1.5.0 src/jsc/WebAssembly.rs | Eco: bun-only

//! Bindings to `JSC::JSWebAssemblyModule`, `JSC::JSWebAssemblyMemory`, and thread-safe owned handles.

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JSWebAssemblyModule = *!?;
pub type JSWebAssemblyMemory = *!?;
pub type RawWasmModule = *!?;
pub type RawSharedWasmMemory = *!?;

pub @c {
    fn JSC__JSWebAssemblyModule__module(module: JSWebAssemblyModule): RawWasmModule;
    fn JSC__JSWebAssemblyModule__create(heap: JsHeap, module: RawWasmModule): JSWebAssemblyModule;
    fn JSC__Wasm__Module__deref(module: RawWasmModule);
    fn JSC__JSWebAssemblyMemory__isInstance(value: JSValue): bool;
    fn JSC__JSWebAssemblyMemory__isShared(memory: JSWebAssemblyMemory): bool;
    fn JSC__JSWebAssemblyMemory__shared(memory: JSWebAssemblyMemory): RawSharedWasmMemory;
    fn JSC__JSWebAssemblyMemory__tryCreateShared(heap: JsHeap, memory: RawSharedWasmMemory): JSWebAssemblyMemory;
    fn JSC__SharedArrayBufferContents__byteLength(memory: RawSharedWasmMemory): usize;
    fn JSC__SharedArrayBufferContents__deref(memory: RawSharedWasmMemory);
}

/// Owned handle to `JSC::Wasm::Module` (`ThreadSafeRefCounted`); deterministically derefs in `~init()`.
pub struct WasmModule {
    raw: RawWasmModule = null,

    /// Extracts an owned `WasmModule` reference from a `JSWebAssemblyModule` cell.
    static fn fromJs(module: JSWebAssemblyModule): WasmModule {
        const ptr = unsafe { JSC__JSWebAssemblyModule__module(module) };
        return WasmModule{ raw: ptr };
    }

    /// Wraps this `WasmModule` back into a `JSWebAssemblyModule` on `heap`.
    fn toJs(heap: JsHeap): JSWebAssemblyModule {
        return unsafe { JSC__JSWebAssemblyModule__create(heap, _.raw) };
    }

    fn isValid(): bool {
        return _.raw != null;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { JSC__Wasm__Module__deref(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned handle to `JSC::SharedArrayBufferContents` (`ThreadSafeRefCounted`); deterministically derefs in `~init()`.
pub struct SharedWasmMemory {
    raw: RawSharedWasmMemory = null,

    /// Returns `null` if the memory is not shared, or if its maximum is zero.
    static fn fromJs(memory: JSWebAssemblyMemory): SharedWasmMemory? {
        const ptr = unsafe { JSC__JSWebAssemblyMemory__shared(memory) };
        if (ptr == null) return null;
        return SharedWasmMemory{ raw: ptr };
    }

    /// Returns the byte length of the shared WebAssembly memory buffer.
    fn byteLength(): usize {
        if (_.raw == null) return 0;
        return unsafe { JSC__SharedArrayBufferContents__byteLength(_.raw) };
    }

    fn rawHandle(): RawSharedWasmMemory {
        return _.raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { JSC__SharedArrayBufferContents__deref(_.raw); }
            _.raw = null;
        }
    }
}

/// Returns whether `value` is an instance of `JSWebAssemblyMemory`.
pub fn isWebAssemblyMemoryInstance(value: JSValue): bool {
    return unsafe { JSC__JSWebAssemblyMemory__isInstance(value) };
}

/// Returns whether a `JSWebAssemblyMemory` cell is backed by shared memory.
pub fn isWebAssemblyMemoryShared(memory: JSWebAssemblyMemory): bool {
    return unsafe { JSC__JSWebAssemblyMemory__isShared(memory) };
}

/// Creates a shared `JSWebAssemblyMemory` on `heap`; without `memory_raw`, its maximum is zero.
pub fn tryCreateSharedWasmMemory(heap: JsHeap, memory_raw: RawSharedWasmMemory): JSWebAssemblyMemory? {
    const cell = unsafe { JSC__JSWebAssemblyMemory__tryCreateShared(heap, memory_raw) };
    if (cell == null) return null;
    return cell;
}
