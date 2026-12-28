#include "root.h"

#include "ZigGlobalObject.h"
#include "JavaScriptCore/JSCJSValue.h"
#include "JavaScriptCore/JSCast.h"
#include "JavaScriptCore/JSArrayBufferView.h"
#include "headers-handwritten.h"
#include "webcore/HTTPHeaderMap.h"
#include <wtf/text/StringImpl.h>
#include <wtf/text/WTFString.h>
#include <openssl/err.h>
#if OS(LINUX)
#include <atomic>
#include <cstdio>
#include <pthread.h>
#include <unistd.h>
#endif

#if !defined(ASAN_ENABLED) && ((defined(__has_feature) && __has_feature(address_sanitizer)) || defined(__SANITIZE_ADDRESS__))
#define ASAN_ENABLED 1
#endif

#if ASAN_ENABLED
#include <sanitizer/lsan_interface.h>
#endif

extern "C" void BunString__toThreadSafe(BunString* str);

namespace Bun {

using namespace JSC;

// Exercises WebCore::lowercaseHeaderName — the Highway-SIMD-backed header-name
// lowercasing used by the Headers iterator — directly from JS so a test can
// check it against a scalar reference across lengths and alignments.
JSC_DEFINE_HOST_FUNCTION(jsFunction_lowercaseHeaderNameSIMD, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto string = callFrame->argument(0).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(JSC::jsString(vm, WebCore::lowercaseHeaderName(string)));
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_arrayBufferViewHasBuffer, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto value = callFrame->argument(0);
    auto view = uncheckedDowncast<WebCore::JSArrayBufferView>(value);
    return JSValue::encode(jsBoolean(view->hasArrayBuffer()));
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_hasReifiedStatic, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto object = callFrame->argument(0).getObject();
    if (!object) {
        return JSValue::encode(jsBoolean(false));
    }

    if (object->hasNonReifiedStaticProperties()) {
        return JSValue::encode(jsBoolean(true));
    }

    return JSValue::encode(jsBoolean(false));
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_lsanDoLeakCheck, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
#if ASAN_ENABLED
    return JSValue::encode(jsNumber(__lsan_do_recoverable_leak_check()));
#endif
    return encodedJSUndefined();
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_isASANEnabled, (JSC::JSGlobalObject*, JSC::CallFrame*))
{
#if ASAN_ENABLED
    return JSC::JSValue::encode(JSC::jsBoolean(true));
#else
    return JSC::JSValue::encode(JSC::jsBoolean(false));
#endif
}

// Returns the net refcount change on the *original* StringImpl after a
// BunString owning one ref to it is passed through BunString__toThreadSafe
// and then released. A correct implementation must return 0; a positive
// value means BunString__toThreadSafe leaked a reference to the original
// StringImpl when it installed the isolated copy.
JSC_DEFINE_HOST_FUNCTION(jsFunction_BunString_toThreadSafeRefCountDelta, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    // Create a fresh, non-static, non-atom StringImpl with exactly one ref
    // held by `original`.
    Ref<WTF::StringImpl> original = WTF::String::fromLatin1("BunString__toThreadSafe leak test").releaseImpl().releaseNonNull();

    const unsigned before = original->refCount();

    // Give the BunString its own ref, mirroring how a Zig-side bun.String
    // owns one reference to the underlying StringImpl.
    original->ref();
    BunString str = { BunStringTag::WTFStringImpl, { .wtf = original.ptr() } };

    BunString__toThreadSafe(&str);

    // Drop whatever the BunString now owns (the isolated copy, or the
    // original if the implementation ever decides no copy is needed).
    ASSERT(str.tag == BunStringTag::WTFStringImpl);
    str.impl.wtf->deref();

    const unsigned after = original->refCount();
    return JSValue::encode(jsNumber(static_cast<int32_t>(after) - static_cast<int32_t>(before)));
}

// BunString__makeThreadShareable and BunString__threadIsolatedCopy do not exist
// in this repo; mirror jsFunction_BunString_toThreadSafeRefCountDelta using
// BunString__toThreadSafe to verify the net refcount delta is 0.
JSC_DEFINE_HOST_FUNCTION(jsFunction_BunString_makeThreadShareableRefCountDelta, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return jsFunction_BunString_toThreadSafeRefCountDelta(globalObject, callFrame);
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_BunString_threadIsolatedCopyRefCountDelta, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return jsFunction_BunString_toThreadSafeRefCountDelta(globalObject, callFrame);
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_takeBoringSSLErrorQueueForTesting, (JSC::JSGlobalObject * globalObject, JSC::CallFrame*))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSArray* out = JSC::constructEmptyArray(globalObject, nullptr, 0);
    RETURN_IF_EXCEPTION(scope, {});
    unsigned index = 0;
    while (uint32_t err = ERR_get_error()) {
        char buf[256];
        ERR_error_string_n(err, buf, sizeof(buf));
        out->putDirectIndex(globalObject, index++, JSC::jsString(vm, WTF::String::fromUTF8(buf)));
        RETURN_IF_EXCEPTION(scope, {});
    }
    return JSValue::encode(out);
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_putBoringSSLErrorForTesting, (JSC::JSGlobalObject*, JSC::CallFrame*))
{
    ERR_put_error(ERR_LIB_USER, 0, 1, __FILE__, __LINE__);
    return JSValue::encode(jsUndefined());
}

extern "C" void Bun__MemoryPressure__emit(JSC::JSGlobalObject* global, int level);
extern "C" bool Bun__MemoryPressure__isInstalled(JSC::JSGlobalObject* global);
extern "C" const uint8_t* Bun__MemoryPressure__psiTriggerPtr();
extern "C" size_t Bun__MemoryPressure__psiTriggerLen();
extern "C" bool Bun__MemoryPressure__psiShouldEmit(uint64_t* lastTotal, bool* hasBaseline, const uint8_t* ptr, size_t len);

JSC_DEFINE_HOST_FUNCTION(jsFunction_emitMemoryPressure, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto str = callFrame->argument(0).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    int level = str == "warning"_s ? 2 : 4;
    Bun__MemoryPressure__emit(defaultGlobalObject(globalObject), level);
    return encodedJSUndefined();
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_isMemoryPressureWatcherInstalled, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return JSValue::encode(jsBoolean(Bun__MemoryPressure__isInstalled(defaultGlobalObject(globalObject))));
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_memoryPressurePsiTrigger, (JSC::JSGlobalObject * globalObject, JSC::CallFrame*))
{
    auto& vm = globalObject->vm();
    const uint8_t* ptr = Bun__MemoryPressure__psiTriggerPtr();
    size_t len = Bun__MemoryPressure__psiTriggerLen();
    return JSValue::encode(JSC::jsString(vm, WTF::String::fromUTF8(std::span<const uint8_t> { ptr, len })));
}

JSC_DEFINE_HOST_FUNCTION(jsFunction_memoryPressurePsiFilter, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    size_t argc = callFrame->argumentCount();
    if (argc < 1) {
        return JSValue::encode(JSC::constructEmptyArray(globalObject, nullptr, 0));
    }
    uint64_t lastTotal = 0;
    bool hasBaseline = false;
    {
        auto armed = callFrame->argument(0).toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        auto utf8 = makeUTF8CString(armed);
        Bun__MemoryPressure__psiShouldEmit(&lastTotal, &hasBaseline, reinterpret_cast<const uint8_t*>(utf8.data()), utf8.length());
    }
    JSC::JSArray* out = JSC::constructEmptyArray(globalObject, nullptr, argc - 1);
    RETURN_IF_EXCEPTION(scope, {});
    for (size_t i = 1; i < argc; i++) {
        auto s = callFrame->argument(i).toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        auto utf8 = makeUTF8CString(s);
        bool emitted = Bun__MemoryPressure__psiShouldEmit(&lastTotal, &hasBaseline, reinterpret_cast<const uint8_t*>(utf8.data()), utf8.length());
        out->putDirectIndex(globalObject, static_cast<unsigned>(i - 1), jsBoolean(emitted));
        RETURN_IF_EXCEPTION(scope, {});
    }
    return JSValue::encode(out);
}

#if OS(LINUX)
static void* noopThreadForTesting(void*)
{
    return nullptr;
}

struct SpawnThreadsShared {
    int iterations;
    int fd;
    bool background;
    std::atomic<int> ready { 0 };
    std::atomic<int> remaining { 0 };
    std::atomic<int> firstError { 0 };
};

static void* spinnerThreadForTesting(void* arg)
{
    auto* shared = static_cast<SpawnThreadsShared*>(arg);
    shared->ready.fetch_add(1, std::memory_order_release);
    for (int i = 0; i < shared->iterations; i++) {
        pthread_t child;
        int rc = pthread_create(&child, nullptr, noopThreadForTesting, nullptr);
        if (rc != 0) {
            int expected = 0;
            shared->firstError.compare_exchange_strong(expected, rc, std::memory_order_relaxed);
            if (shared->fd >= 0) {
                char buf[64];
                int n = snprintf(buf, sizeof(buf), "pthread_create failed: %d\n", rc);
                if (n > 0) {
                    ssize_t ignored = ::write(shared->fd, buf, static_cast<size_t>(n));
                    (void)ignored;
                }
            }
            break;
        }
        pthread_join(child, nullptr);
    }
    if (shared->background && shared->firstError.load(std::memory_order_relaxed) == 0) {
        if (shared->fd >= 0) {
            static constexpr const char msg[] = "exhausted\n";
            ssize_t ignored = ::write(shared->fd, msg, sizeof(msg) - 1);
            (void)ignored;
        }
    }
    if (shared->background && shared->remaining.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        delete shared;
    }
    return nullptr;
}
#endif

JSC_DEFINE_HOST_FUNCTION(jsFunction_spawnThreadsForTesting, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
#if OS(LINUX)
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    int iterations = callFrame->argument(0).toInt32(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    int fd = callFrame->argument(1).toInt32(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    int threadCount = callFrame->argument(2).toInt32(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    bool background = callFrame->argumentCount() >= 4 ? callFrame->argument(3).toBoolean(globalObject) : false;
    RETURN_IF_EXCEPTION(scope, {});
    if (threadCount <= 0)
        return JSValue::encode(jsNumber(0));

    auto* shared = new SpawnThreadsShared { iterations, fd, background };
    shared->remaining.store(background ? threadCount + 1 : threadCount, std::memory_order_relaxed);

    pthread_t* handles = background ? nullptr : new pthread_t[static_cast<size_t>(threadCount)];
    int started = 0;
    int startErr = 0;
    for (int i = 0; i < threadCount; i++) {
        pthread_t t;
        int rc = pthread_create(&t, nullptr, spinnerThreadForTesting, shared);
        if (rc != 0) {
            startErr = rc;
            break;
        }
        started++;
        if (background) {
            pthread_detach(t);
        } else {
            handles[i] = t;
        }
    }

    if (background) {
        while (shared->ready.load(std::memory_order_acquire) < started) {
            usleep(100);
        }
        int drop = (threadCount - started) + 1;
        if (shared->remaining.fetch_sub(drop, std::memory_order_acq_rel) == drop) {
            delete shared;
        }
        return JSValue::encode(jsNumber(startErr));
    }

    for (int i = 0; i < started; i++) {
        pthread_join(handles[i], nullptr);
    }
    delete[] handles;
    int err = startErr != 0 ? startErr : shared->firstError.load(std::memory_order_relaxed);
    delete shared;
    return JSValue::encode(jsNumber(err));
#else
    (void)globalObject;
    (void)callFrame;
    return JSValue::encode(jsNumber(0));
#endif
}

}
