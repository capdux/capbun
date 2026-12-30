#include "blob.h"
#include "ZigGeneratedClasses.h"

extern "C" JSC::EncodedJSValue SYSV_ABI Blob__create(JSC::JSGlobalObject* globalObject, void* impl);
extern "C" void Blob__setAsFile(void* impl, BunString* filename);

namespace WebCore {

JSC::JSValue toJS(JSC::JSGlobalObject* lexicalGlobalObject, JSDOMGlobalObject* globalObject, WebCore::Blob& impl)
{
    if (auto* cached = impl.jsObject())
        return cached;

    auto fileNameStr = impl.fileName();
    if (!fileNameStr.isNull()) {
        BunString filename = Bun::toString(fileNameStr);
        Blob__setAsFile(impl.impl(), &filename);
    }

    JSC::JSValue result = JSC::JSValue::decode(Blob__create(lexicalGlobalObject, Blob__dupe(impl.impl())));
    if (result.isObject())
        impl.setJSObject(lexicalGlobalObject->vm(), JSC::asObject(result));
    return result;
}

JSC::JSValue toJSNewlyCreated(JSC::JSGlobalObject* lexicalGlobalObject, JSDOMGlobalObject* globalObject, Ref<WebCore::Blob>&& impl)
{
    auto fileNameStr = impl->fileName();

    JSC::EncodedJSValue encoded = Blob__create(lexicalGlobalObject, impl->impl());
    if (!fileNameStr.isNull()) {
        BunString filename = Bun::toString(fileNameStr);
        JSBlob* blob = uncheckedDowncast<JSBlob>(JSC::JSValue::decode(encoded));
        Blob__setAsFile(blob->wrapped(), &filename);
    }

    return JSC::JSValue::decode(encoded);
}

size_t Blob::memoryCost() const
{
    return sizeof(Blob) + JSBlob::memoryCost(impl());
}

}
