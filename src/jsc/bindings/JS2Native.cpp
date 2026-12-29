#include "root.h"
#include "JS2Native.h"

#include <JavaScriptCore/BuiltinUtils.h>
#include <JavaScriptCore/JSFunction.h>
#include <JavaScriptCore/JSGlobalObject.h>

#include "ZigGlobalObject.h"

#include "GeneratedJS2Native.h"
#include "wtf/Assertions.h"

extern "C" JSC::EncodedJSValue ByteBlob__JSReadableStreamSource__load(JSC::JSGlobalObject* global);
extern "C" JSC::EncodedJSValue FileReader__JSReadableStreamSource__load(JSC::JSGlobalObject* global);
extern "C" JSC::EncodedJSValue ByteStream__JSReadableStreamSource__load(JSC::JSGlobalObject* global);

namespace Bun {
namespace JS2Native {

JSC::JSValue nativeBinding(JSC::JSGlobalObject* globalObject, uint32_t index)
{
    RELEASE_ASSERT(
        index < JS2NATIVE_COUNT,
        "In call to $lazy, got invalid id '%u'. This is a bug in Bun's JS2Native code generator.",
        index);
    return JS2NativeGenerated::callJS2Native(index, uncheckedDowncast<Zig::GlobalObject>(globalObject));
}

// This is the implementation of the generated $lazy
JSC_DEFINE_HOST_FUNCTION(jsDollarLazy, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callFrame))
{
    JSC::JSValue target = callFrame->uncheckedArgument(0);

#if ASSERT_ENABLED
    ASSERT_WITH_MESSAGE(target.isInt32(), "In call to $lazy: expected Int32, got %s", makeUTF8CString(target.toWTFString(lexicalGlobalObject)).legacyCStringPointer());
#endif

    int id = target.asInt32();
    RELEASE_ASSERT(
        id <= JS2NATIVE_COUNT && id >= 0,
        "In call to $lazy, got invalid id '%d'. This is a bug in Bun's JS2Native code generator.",
        id);
    return JSValue::encode(nativeBinding(lexicalGlobalObject, static_cast<uint32_t>(id)));
}

} // namespace JS2Native
} // namespace Bun
