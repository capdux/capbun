#include "root.h"
#include "ZigGlobalObject.h"

#include "helpers.h"
#include "JSEnvironmentVariableMap.h"

#include <JavaScriptCore/JSObject.h>
#include <JavaScriptCore/ObjectConstructor.h>
#include <JavaScriptCore/JSArray.h>
#include <JavaScriptCore/JSArrayInlines.h>
#include <JavaScriptCore/JSString.h>
#include <JavaScriptCore/JSStringInlines.h>
#include <JavaScriptCore/DateInstance.h>
#include <JavaScriptCore/HeapIterationScope.h>
#include <JavaScriptCore/MarkedSpaceInlines.h>
#include <JavaScriptCore/SubspaceInlines.h>

#include "BunClientData.h"
#include "ErrorCode.h"
#include "wtf/Compiler.h"
#include "wtf/Forward.h"
#include "WebCoreJSBuiltins.h"

using namespace JSC;

extern "C" size_t Bun__getEnvCount(JSGlobalObject* globalObject, void** list_ptr);
extern "C" size_t Bun__getEnvKey(void* list, size_t index, unsigned char** out);

extern "C" bool Bun__getEnvValue(JSGlobalObject* globalObject, ZigString* name, ZigString* value);
extern "C" bool Bun__getEnvValueBunString(JSGlobalObject* globalObject, BunString* name, BunString* value);
static bool isProxyEnvVarName(JSC::PropertyName propertyName)
{
    if (propertyName.isSymbol()) return false;
    return propertyName == "HTTP_PROXY"_s || propertyName == "http_proxy"_s
        || propertyName == "HTTPS_PROXY"_s || propertyName == "https_proxy"_s
        || propertyName == "ALL_PROXY"_s || propertyName == "all_proxy"_s
        || propertyName == "NO_PROXY"_s || propertyName == "no_proxy"_s;
}

extern "C" void Bun__setEnvValue(JSGlobalObject* globalObject, BunString* name, BunString* value);

extern "C" bool isBunTest;
extern "C" void Bun__VM__restoreTestTimeZone(void* bunVM);

namespace Bun {

using namespace WebCore;

void invalidateLiveDateInstanceCaches(JSC::VM& vm)
{
    auto& space = vm.heap.dateInstanceSpace;
    space.forEachDirectory([](JSC::BlockDirectory& directory) { directory.stopAllocating(); });
    space.forEachLiveCell([](JSC::HeapCell* cell, JSC::HeapCell::Kind) -> IterationStatus {
        static_cast<JSC::DateInstance*>(static_cast<JSC::JSCell*>(cell))->invalidateCachedLocalGregorianDateTime();
        return IterationStatus::Continue;
    });
    space.forEachDirectory([](JSC::BlockDirectory& directory) { directory.resumeAllocating(); });
}

void resetDateCachesAfterTimeZoneChange(JSC::VM& vm)
{
    WTF::timeZoneDidChange();
    vm.dateCache.clearForTimeZoneChange();
    invalidateLiveDateInstanceCaches(vm);
}

JSC_DEFINE_CUSTOM_GETTER(jsGetterEnvironmentVariable, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* thisObject = dynamicDowncast<JSObject>(JSValue::decode(thisValue));
    if (!thisObject) [[unlikely]]
        return JSValue::encode(jsUndefined());

    ZigString name = toZigString(propertyName.publicName());
    ZigString value = { nullptr, 0 };

    if (name.len == 0) [[unlikely]]
        return JSValue::encode(jsUndefined());

    if (!Bun__getEnvValue(globalObject, &name, &value)) {
        return JSValue::encode(jsUndefined());
    }

    JSValue result = jsString(vm, Zig::toStringCopy(value));
    thisObject->putDirect(vm, propertyName, result, 0);
    return JSValue::encode(result);
}

static bool isEnvironmentVariableMap(JSC::JSObject* object);

static bool definePropertyOnNonEnvReceiver(JSGlobalObject* globalObject, JSC::JSObject* object, JSC::PropertyName propertyName, JSC::EncodedJSValue value)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::PropertyDescriptor descriptor(JSValue::decode(value), 0);
    RELEASE_AND_RETURN(scope, object->methodTable()->defineOwnProperty(object, globalObject, propertyName, descriptor, false));
}

JSC_DEFINE_CUSTOM_SETTER(jsSetterEnvironmentVariable, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    JSC::JSObject* object = JSValue::decode(thisValue).getObject();
    if (!object)
        return false;
    if (!isEnvironmentVariableMap(object))
        return definePropertyOnNonEnvReceiver(globalObject, object, propertyName, value);

    auto string = JSValue::decode(value).toString(globalObject);
    if (!string) [[unlikely]]
        return false;

    object->putDirect(vm, propertyName, string, 0);
    return true;
}

// Proxy-related env vars (HTTP_PROXY, HTTPS_PROXY, NO_PROXY and lowercase
// variants) are read by fetch()'s Zig-side proxy resolution via
// env_loader.getHttpProxyFor(). Writes from JS must sync back to the Zig env
// map so runtime changes take effect. Unlike the generic getter, this does
// NOT cache on the JS object — the Zig env map is the single source of truth
// so set-then-get stays consistent and the CustomAccessor isn't clobbered.
JSC_DEFINE_CUSTOM_GETTER(jsGetterProxyEnvironmentVariable, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisObject = dynamicDowncast<JSObject>(JSValue::decode(thisValue));
    if (!thisObject) [[unlikely]]
        return JSValue::encode(jsUndefined());

    BunString name = Bun::toStringView(propertyName.publicName());
    BunString value = { BunStringTag::Dead };
    if (!Bun__getEnvValueBunString(globalObject, &name, &value)) {
        return JSValue::encode(jsUndefined());
    }
    RELEASE_AND_RETURN(scope, JSValue::encode(jsString(vm, value.toWTFString())));
}

JSC_DEFINE_CUSTOM_SETTER(jsSetterProxyEnvironmentVariable, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSObject* object = JSValue::decode(thisValue).getObject();
    if (!object)
        return false;
    if (!isEnvironmentVariableMap(object))
        RELEASE_AND_RETURN(scope, definePropertyOnNonEnvReceiver(globalObject, object, propertyName, value));

    auto* string = JSValue::decode(value).toString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);
    if (!string) [[unlikely]]
        return false;

    auto view = string->view(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    BunString name = Bun::toStringView(propertyName.publicName());
    BunString val = Bun::toStringView(view);
    Bun__setEnvValue(globalObject, &name, &val);

    JSC::PropertySlot slot(object, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
    bool hasOwn = object->getOwnPropertySlot(object, globalObject, propertyName, slot);
    RETURN_IF_EXCEPTION(scope, false);
    if (hasOwn && (slot.attributes() & JSC::PropertyAttribute::DontEnum)) {
        auto* cgs = JSC::CustomGetterSetter::create(vm, jsGetterProxyEnvironmentVariable, jsSetterProxyEnvironmentVariable);
        object->deleteProperty(globalObject, propertyName);
        RETURN_IF_EXCEPTION(scope, false);
        object->putDirectCustomAccessor(vm, propertyName, cgs, JSC::PropertyAttribute::CustomAccessor | 0);
    }

    return true;
}

JSC_DEFINE_CUSTOM_GETTER(jsTimeZoneEnvironmentVariableGetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* thisObject = dynamicDowncast<JSObject>(JSValue::decode(thisValue));
    if (!thisObject) [[unlikely]]
        return JSValue::encode(jsUndefined());

    auto* clientData = WebCore::clientData(vm);

    ZigString name = toZigString(propertyName.publicName());
    ZigString value = { nullptr, 0 };

    auto hasExistingValue = thisObject->getIfPropertyExists(globalObject, clientData->builtinNames().dataPrivateName());
    RETURN_IF_EXCEPTION(scope, {});
    if (hasExistingValue) {
        return JSValue::encode(hasExistingValue);
    }

    if (!Bun__getEnvValue(globalObject, &name, &value) || value.len == 0) {
        return JSValue::encode(jsUndefined());
    }

    JSValue out = jsString(vm, Zig::toStringCopy(value));
    thisObject->putDirect(vm, clientData->builtinNames().dataPrivateName(), out, 0);

    return JSValue::encode(out);
}

// In Node.js, the "TZ" environment variable is special.
// Setting it automatically updates the timezone.
// We also expose an explicit setTimeZone function in bun:jsc
JSC_DEFINE_CUSTOM_SETTER(jsTimeZoneEnvironmentVariableSetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    JSC::JSObject* object = JSValue::decode(thisValue).getObject();
    if (!object)
        return false;
    if (!isEnvironmentVariableMap(object))
        return definePropertyOnNonEnvReceiver(globalObject, object, propertyName, value);

    JSValue decodedValue = JSValue::decode(value);
    if (decodedValue.isString()) {
        auto timeZoneName = decodedValue.toWTFString(globalObject);
        if (timeZoneName.length() < 32) {
            if (WTF::setTimeZoneOverride(timeZoneName)) {
                resetDateCachesAfterTimeZoneChange(vm);
            }
        }
    }

    auto* clientData = WebCore::clientData(vm);
    auto* builtinNames = &clientData->builtinNames();
    auto privateName = builtinNames->dataPrivateName();
    object->putDirect(vm, privateName, JSValue::decode(value), 0);

    // TODO: this is an assertion failure
    // Recreate this because the property visibility needs to be set correctly
    // object->putDirectWithoutTransition(vm, propertyName, JSC::CustomGetterSetter::create(vm, jsTimeZoneEnvironmentVariableGetter, jsTimeZoneEnvironmentVariableSetter), JSC::PropertyAttribute::CustomAccessor | 0);
    return true;
}

extern "C" int Bun__getTLSRejectUnauthorizedValue();
extern "C" void Bun__setTLSRejectUnauthorizedValue(int value);
extern "C" int Bun__getVerboseFetchValue();
extern "C" int Bun__setVerboseFetchValue(int value);

ALWAYS_INLINE static Identifier NODE_TLS_REJECT_UNAUTHORIZED_PRIVATE_PROPERTY(VM& vm)
{
    auto* clientData = WebCore::clientData(vm);
    auto& builtinNames = clientData->builtinNames();
    // We just pick one to reuse. This will never be exposed to a user. And we
    // don't want to pay the cost of adding another one.
    return builtinNames.textDecoderStreamDecoderPrivateName();
}

ALWAYS_INLINE static Identifier BUN_CONFIG_VERBOSE_FETCH_PRIVATE_PROPERTY(VM& vm)
{
    auto* clientData = WebCore::clientData(vm);
    auto& builtinNames = clientData->builtinNames();
    // We just pick one to reuse. This will never be exposed to a user. And we
    // don't want to pay the cost of adding another one.
    return builtinNames.textEncoderStreamEncoderPrivateName();
}

JSC_DEFINE_CUSTOM_GETTER(jsNodeTLSRejectUnauthorizedGetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* thisObject = dynamicDowncast<JSObject>(JSValue::decode(thisValue));
    if (!thisObject) [[unlikely]]
        return JSValue::encode(jsUndefined());

    const auto& privateName = NODE_TLS_REJECT_UNAUTHORIZED_PRIVATE_PROPERTY(vm);
    JSValue result = thisObject->getDirect(vm, privateName);
    if (result) [[unlikely]] {
        return JSValue::encode(result);
    }

    ZigString name = toZigString(propertyName.publicName());
    ZigString value = { nullptr, 0 };

    if (!Bun__getEnvValue(globalObject, &name, &value) || value.len == 0) {
        return JSValue::encode(jsUndefined());
    }

    return JSValue::encode(jsString(vm, Zig::toStringCopy(value)));
}

JSC_DEFINE_CUSTOM_SETTER(jsNodeTLSRejectUnauthorizedSetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    JSC::JSObject* object = JSValue::decode(thisValue).getObject();
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (!object)
        return false;
    if (!isEnvironmentVariableMap(object))
        RELEASE_AND_RETURN(scope, definePropertyOnNonEnvReceiver(globalObject, object, propertyName, value));

    JSValue decodedValue = JSValue::decode(value);
    WTF::String str = decodedValue.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    // TODO: only check "0". Node doesn't check both. But we already did. So we
    // should wait to do that until Bun v1.2.0.
    if (str == "0"_s || str == "false"_s) {
        Bun__setTLSRejectUnauthorizedValue(0);
    } else {
        Bun__setTLSRejectUnauthorizedValue(1);
    }

    const auto& privateName = NODE_TLS_REJECT_UNAUTHORIZED_PRIVATE_PROPERTY(vm);
    object->putDirect(vm, privateName, JSValue::decode(value), 0);

    // TODO: this is an assertion failure
    // Recreate this because the property visibility needs to be set correctly
    // object->putDirectWithoutTransition(vm, propertyName, JSC::CustomGetterSetter::create(vm, jsTimeZoneEnvironmentVariableGetter, jsTimeZoneEnvironmentVariableSetter), JSC::PropertyAttribute::CustomAccessor | 0);
    return true;
}

JSC_DEFINE_CUSTOM_GETTER(jsBunConfigVerboseFetchGetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* thisObject = dynamicDowncast<JSObject>(JSValue::decode(thisValue));
    if (!thisObject) [[unlikely]]
        return JSValue::encode(jsUndefined());

    const auto& privateName = BUN_CONFIG_VERBOSE_FETCH_PRIVATE_PROPERTY(vm);
    JSValue result = thisObject->getDirect(vm, privateName);
    if (result) [[unlikely]] {
        return JSValue::encode(result);
    }

    ZigString name = toZigString(propertyName.publicName());
    ZigString value = { nullptr, 0 };

    if (!Bun__getEnvValue(globalObject, &name, &value) || value.len == 0) {
        return JSValue::encode(jsUndefined());
    }

    return JSValue::encode(jsString(vm, Zig::toStringCopy(value)));
}

JSC_DEFINE_CUSTOM_SETTER(jsBunConfigVerboseFetchSetter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    VM& vm = globalObject->vm();
    JSC::JSObject* object = JSValue::decode(thisValue).getObject();
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (!object)
        return false;
    if (!isEnvironmentVariableMap(object))
        RELEASE_AND_RETURN(scope, definePropertyOnNonEnvReceiver(globalObject, object, propertyName, value));

    JSValue decodedValue = JSValue::decode(value);
    WTF::String str = decodedValue.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    if (str == "1"_s || str == "true"_s) {
        Bun__setVerboseFetchValue(1);
    } else if (str == "curl"_s) {
        Bun__setVerboseFetchValue(2);
    } else {
        Bun__setVerboseFetchValue(0);
    }

    const auto& privateName = BUN_CONFIG_VERBOSE_FETCH_PRIVATE_PROPERTY(vm);
    object->putDirect(vm, privateName, JSValue::decode(value), 0);

    // TODO: this is an assertion failure
    // Recreate this because the property visibility needs to be set correctly
    // object->putDirectWithoutTransition(vm, propertyName, JSC::CustomGetterSetter::create(vm, jsTimeZoneEnvironmentVariableGetter, jsTimeZoneEnvironmentVariableSetter), JSC::PropertyAttribute::CustomAccessor | 0);
    return true;
}

#if OS(WINDOWS)
extern "C" void Bun__Process__editWindowsEnvVar(BunString, BunString);

JSC_DEFINE_HOST_FUNCTION(jsEditWindowsEnvVar, (JSGlobalObject * global, JSC::CallFrame* callFrame))
{
    auto scope = DECLARE_THROW_SCOPE(global->vm());
    ASSERT(callFrame->argumentCount() == 2);
    ASSERT(callFrame->uncheckedArgument(0).isString());
    WTF::String string1 = callFrame->uncheckedArgument(0).toWTFString(global);
    RETURN_IF_EXCEPTION(scope, {});
    JSValue arg2 = callFrame->uncheckedArgument(1);
    ASSERT(arg2.isNull() || arg2.isString());
    if (arg2.isCell()) {
        WTF::String string2 = arg2.toWTFString(global);
        RETURN_IF_EXCEPTION(scope, {});
        Bun__Process__editWindowsEnvVar(Bun::toString(string1), Bun::toString(string2));
    } else {
        Bun__Process__editWindowsEnvVar(Bun::toString(string1), { .tag = BunStringTag::Dead });
    }
    RELEASE_AND_RETURN(scope, JSValue::encode(jsUndefined()));
}
#endif

class JSEnvironmentVariableMap final : public JSC::JSDestructibleObject {
public:
    using Base = JSC::JSDestructibleObject;
    static constexpr JSC::DestructionMode needsDestruction = NeedsDestruction;
    static constexpr unsigned StructureFlags = Base::StructureFlags | JSC::OverridesPut | JSC::OverridesGetOwnPropertySlot | JSC::OverridesGetOwnPropertyNames | JSC::InterceptsGetOwnPropertySlotByIndexEvenWhenLengthIsNotZero;

    DECLARE_INFO;

    template<typename, JSC::SubspaceAccess mode>
    static JSC::GCClient::IsoSubspace* subspaceFor(JSC::VM& vm)
    {
        if constexpr (mode == JSC::SubspaceAccess::Concurrently)
            return nullptr;
        return WebCore::subspaceForImpl<JSEnvironmentVariableMap, WebCore::UseCustomHeapCellType::No>(
            vm,
            [](auto& spaces) { return spaces.m_clientSubspaceForJSEnvironmentVariableMap.get(); },
            [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForJSEnvironmentVariableMap = std::forward<decltype(space)>(space); },
            [](auto& spaces) { return spaces.m_subspaceForJSEnvironmentVariableMap.get(); },
            [](auto& spaces, auto&& space) { spaces.m_subspaceForJSEnvironmentVariableMap = std::forward<decltype(space)>(space); });
    }

    static JSC::Structure* createStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSValue prototype)
    {
        return JSC::Structure::create(vm, globalObject, prototype, JSC::TypeInfo(JSC::ObjectType, StructureFlags), info());
    }

    static JSEnvironmentVariableMap* create(JSC::VM& vm, JSC::Structure* structure, RefPtr<SharedEnvStore>&& sharedStore = nullptr)
    {
        JSEnvironmentVariableMap* ptr = new (NotNull, JSC::allocateCell<JSEnvironmentVariableMap>(vm)) JSEnvironmentVariableMap(vm, structure, WTF::move(sharedStore));
        ptr->finishCreation(vm);
        return ptr;
    }

    static void destroy(JSC::JSCell* cell)
    {
        static_cast<JSEnvironmentVariableMap*>(cell)->~JSEnvironmentVariableMap();
    }

    void attachSharedStore(Ref<SharedEnvStore>&& sharedStore)
    {
        m_sharedStore = WTF::move(sharedStore);
    }

    static bool getOwnPropertySlot(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::PropertySlot& slot);
    static bool getOwnPropertySlotByIndex(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, unsigned propertyName, JSC::PropertySlot& slot);
    static bool put(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::JSValue value, JSC::PutPropertySlot& slot);
    static bool putByIndex(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, unsigned propertyName, JSC::JSValue value, bool shouldThrow);
    static bool deleteProperty(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::DeletePropertySlot& slot);
    static bool deletePropertyByIndex(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, unsigned propertyName);
    static void getOwnPropertyNames(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyNameArrayBuilder& propertyNames, JSC::DontEnumPropertiesMode mode);
    static bool defineOwnProperty(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, const JSC::PropertyDescriptor& descriptor, bool shouldThrow);

private:
    JSEnvironmentVariableMap(JSC::VM& vm, JSC::Structure* structure, RefPtr<SharedEnvStore>&& sharedStore)
        : Base(vm, structure)
        , m_sharedStore(WTF::move(sharedStore))
    {
    }

    RefPtr<SharedEnvStore> m_sharedStore;
};

const ClassInfo JSEnvironmentVariableMap::s_info = { "Object"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSEnvironmentVariableMap) };

static bool isEnvironmentVariableMap(JSC::JSObject* object)
{
    return object->inherits<JSEnvironmentVariableMap>();
}

bool JSEnvironmentVariableMap::getOwnPropertySlot(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::PropertySlot& slot)
{
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(object);
    if (thisObject->m_sharedStore && !propertyName.isSymbol()) {
        if (auto value = thisObject->m_sharedStore->get(propertyName.publicName())) {
            slot.setValue(thisObject, 0, jsString(globalObject->vm(), *value));
            return true;
        }
        return false;
    }
    return Base::getOwnPropertySlot(object, globalObject, propertyName, slot);
}

bool JSEnvironmentVariableMap::getOwnPropertySlotByIndex(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, unsigned propertyName, JSC::PropertySlot& slot)
{
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(object);
    if (thisObject->m_sharedStore) {
        return getOwnPropertySlot(object, globalObject, Identifier::from(globalObject->vm(), propertyName), slot);
    }
    return Base::getOwnPropertySlotByIndex(object, globalObject, propertyName, slot);
}

bool JSEnvironmentVariableMap::put(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::JSValue value, JSC::PutPropertySlot& slot)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(cell);

    if (slot.thisValue() != cell) {
        RELEASE_AND_RETURN(scope, Base::put(cell, globalObject, propertyName, value, slot));
    }

    if (propertyName.isSymbol()) {
        JSC::throwTypeError(globalObject, scope, "Cannot convert a Symbol value to a string"_s);
        return false;
    }

    WTF::String str = value.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    if (!propertyName.publicName() || propertyName.publicName()->isEmpty()) {
        slot.disableCaching();
        return true;
    }

    if (thisObject->m_sharedStore) {
        if (propertyName == "NODE_TLS_REJECT_UNAUTHORIZED"_s) {
            if (str == "0"_s || str == "false"_s) {
                Bun__setTLSRejectUnauthorizedValue(0);
            } else {
                Bun__setTLSRejectUnauthorizedValue(1);
            }
        }
        thisObject->m_sharedStore->set(propertyName.publicName(), str);
        slot.disableCaching();
        return true;
    }

    if (propertyName == "TZ"_s && WTF::isMainThread() && !thisObject->getDirect(vm, propertyName)) {
        bool extensible = thisObject->isExtensible(globalObject);
        RETURN_IF_EXCEPTION(scope, false);
        if (extensible) {
            thisObject->putDirectCustomAccessor(
                vm,
                propertyName,
                JSC::CustomGetterSetter::create(vm, jsTimeZoneEnvironmentVariableGetter, jsTimeZoneEnvironmentVariableSetter),
                JSC::PropertyAttribute::CustomAccessor | 0);
        }
    }

    if (propertyName == "NODE_TLS_REJECT_UNAUTHORIZED"_s && !thisObject->getDirect(vm, propertyName)) {
        bool extensible = thisObject->isExtensible(globalObject);
        RETURN_IF_EXCEPTION(scope, false);
        if (extensible) {
            thisObject->putDirectCustomAccessor(
                vm,
                propertyName,
                JSC::CustomGetterSetter::create(vm, jsNodeTLSRejectUnauthorizedGetter, jsNodeTLSRejectUnauthorizedSetter),
                JSC::PropertyAttribute::CustomAccessor | 0);
        }
    }

    if (isProxyEnvVarName(propertyName) && !thisObject->getDirect(vm, propertyName)) {
        bool extensible = thisObject->isExtensible(globalObject);
        RETURN_IF_EXCEPTION(scope, false);
        if (extensible) {
            thisObject->putDirectCustomAccessor(
                vm,
                propertyName,
                JSC::CustomGetterSetter::create(vm, jsGetterProxyEnvironmentVariable, jsSetterProxyEnvironmentVariable),
                JSC::PropertyAttribute::CustomAccessor | 0);
        }
    }

    slot.disableCaching();
    RELEASE_AND_RETURN(scope, Base::put(cell, globalObject, propertyName, JSC::jsString(vm, str), slot));
}

bool JSEnvironmentVariableMap::putByIndex(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, unsigned propertyName, JSC::JSValue value, bool shouldThrow)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(cell);

    WTF::String str = value.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    if (thisObject->m_sharedStore) {
        thisObject->m_sharedStore->set(Identifier::from(vm, propertyName).string(), str);
        return true;
    }

    RELEASE_AND_RETURN(scope, Base::putByIndex(cell, globalObject, propertyName, JSC::jsString(vm, str), shouldThrow));
}

bool JSEnvironmentVariableMap::deleteProperty(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, JSC::DeletePropertySlot& slot)
{
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(cell);
    if (thisObject->m_sharedStore && !propertyName.isSymbol()) {
        if (propertyName == "NODE_TLS_REJECT_UNAUTHORIZED"_s) {
            Bun__setTLSRejectUnauthorizedValue(-1);
        }
        thisObject->m_sharedStore->remove(propertyName.publicName());
        return true;
    }

    if (!thisObject->m_sharedStore && WTF::isMainThread() && propertyName == "TZ"_s) {
        VM& vm = globalObject->vm();
        auto* clientData = WebCore::clientData(vm);
        JSC::DeletePropertySlot privateSlot;
        Base::deleteProperty(cell, globalObject, clientData->builtinNames().dataPrivateName(), privateSlot);
        if (isBunTest) {
            Bun__VM__restoreTestTimeZone(Bun::vm(globalObject));
        } else {
            WTF::setTimeZoneOverride(""_s);
            resetDateCachesAfterTimeZoneChange(vm);
        }
    }

    if (propertyName == "NODE_TLS_REJECT_UNAUTHORIZED"_s) {
        VM& vm = globalObject->vm();
        Bun__setTLSRejectUnauthorizedValue(-1);
        const auto& privateName = NODE_TLS_REJECT_UNAUTHORIZED_PRIVATE_PROPERTY(vm);
        JSC::DeletePropertySlot privateSlot;
        Base::deleteProperty(cell, globalObject, privateName, privateSlot);
    }
    if (isProxyEnvVarName(propertyName)) {
        BunString name = Bun::toString(propertyName.publicName());
        BunString empty = BunStringEmpty;
        Bun__setEnvValue(globalObject, &name, &empty);
    }
    return Base::deleteProperty(cell, globalObject, propertyName, slot);
}

bool JSEnvironmentVariableMap::deletePropertyByIndex(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject, unsigned propertyName)
{
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(cell);
    if (thisObject->m_sharedStore) {
        JSC::DeletePropertySlot slot;
        return deleteProperty(cell, globalObject, Identifier::from(globalObject->vm(), propertyName), slot);
    }
    return Base::deletePropertyByIndex(cell, globalObject, propertyName);
}

void JSEnvironmentVariableMap::getOwnPropertyNames(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyNameArrayBuilder& propertyNames, JSC::DontEnumPropertiesMode mode)
{
    auto* thisObject = static_cast<JSEnvironmentVariableMap*>(object);
    if (thisObject->m_sharedStore) {
        VM& vm = globalObject->vm();
        auto keys = thisObject->m_sharedStore->keys();
        for (const auto& key : keys) {
            propertyNames.add(Identifier::fromString(vm, key));
        }
        if (mode == JSC::DontEnumPropertiesMode::Include) {
            Base::getOwnPropertyNames(object, globalObject, propertyNames, mode);
        }
        return;
    }
    Base::getOwnPropertyNames(object, globalObject, propertyNames, mode);
}

bool JSEnvironmentVariableMap::defineOwnProperty(JSC::JSObject* object, JSC::JSGlobalObject* globalObject, JSC::PropertyName propertyName, const JSC::PropertyDescriptor& descriptor, bool shouldThrow)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (propertyName.isSymbol()) {
        if (shouldThrow) {
            JSC::throwTypeError(globalObject, scope, "Cannot convert a Symbol value to a string"_s);
        }
        return false;
    }

    if (descriptor.isAccessorDescriptor()) {
        if (shouldThrow) {
            scope.throwException(globalObject, Bun::createError(globalObject, Bun::ErrorCode::ERR_INVALID_OBJECT_DEFINE_PROPERTY, "'process.env' does not accept an accessor(getter/setter) descriptor"_s));
        }
        return false;
    }

    if (!(descriptor.value() && descriptor.configurablePresent() && descriptor.configurable()
            && descriptor.writablePresent() && descriptor.writable()
            && descriptor.enumerablePresent() && descriptor.enumerable())) {
        if (shouldThrow) {
            scope.throwException(globalObject, Bun::createError(globalObject, Bun::ErrorCode::ERR_INVALID_OBJECT_DEFINE_PROPERTY, "'process.env' only accepts a configurable, writable, and enumerable data descriptor"_s));
        }
        return false;
    }

    JSC::PutPropertySlot slot(object, shouldThrow);
    RELEASE_AND_RETURN(scope, put(object, globalObject, propertyName, descriptor.value(), slot));
}

JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    void* list;
    size_t count = Bun__getEnvCount(globalObject, &list);
    auto* structure = JSEnvironmentVariableMap::createStructure(vm, globalObject, globalObject->objectPrototype());
    auto* object = JSEnvironmentVariableMap::create(vm, structure);

#if OS(WINDOWS)
    JSArray* keyArray = constructEmptyArray(globalObject, nullptr, count);
    RETURN_IF_EXCEPTION(scope, {});
#endif

    static NeverDestroyed<String> TZ = MAKE_STATIC_STRING_IMPL("TZ");
    String NODE_TLS_REJECT_UNAUTHORIZED = String("NODE_TLS_REJECT_UNAUTHORIZED"_s);
    String BUN_CONFIG_VERBOSE_FETCH = String("BUN_CONFIG_VERBOSE_FETCH"_s);
    bool hasTZ = false;
    bool hasNodeTLSRejectUnauthorized = false;
    bool hasBunConfigVerboseFetch = false;

    // Proxy-related env vars need write-back to the Zig env map so that
    // fetch()'s getHttpProxyFor() observes runtime changes.
    static constexpr ASCIILiteral proxyVarNames[] = {
        "HTTP_PROXY"_s,
        "http_proxy"_s,
        "HTTPS_PROXY"_s,
        "https_proxy"_s,
        "ALL_PROXY"_s,
        "all_proxy"_s,
        "NO_PROXY"_s,
        "no_proxy"_s,
    };
    constexpr size_t proxyVarCount = std::size(proxyVarNames);
    bool hasProxyVar[proxyVarCount] = {};

    auto isProxyVar = [&](const String& name) -> std::optional<size_t> {
        for (size_t j = 0; j < proxyVarCount; j++) {
            if (name == proxyVarNames[j]) return j;
        }
        return std::nullopt;
    };

    auto* cached_getter_setter = JSC::CustomGetterSetter::create(vm, jsGetterEnvironmentVariable, nullptr);
    auto* proxy_getter_setter = JSC::CustomGetterSetter::create(vm, jsGetterProxyEnvironmentVariable, jsSetterProxyEnvironmentVariable);

    for (size_t i = 0; i < count; i++) {
        unsigned char* chars;
        size_t len = Bun__getEnvKey(list, i, &chars);
        // We can't really trust that the OS gives us valid UTF-8
        auto name = String::fromUTF8ReplacingInvalidSequences(std::span { chars, len });
#if OS(WINDOWS)
        keyArray->putByIndexInline(globalObject, (unsigned)i, jsString(vm, name), false);
#endif
        if (name == TZ) {
            hasTZ = true;
            continue;
        }
        if (name == NODE_TLS_REJECT_UNAUTHORIZED) {
            hasNodeTLSRejectUnauthorized = true;
            continue;
        }
        if (name == BUN_CONFIG_VERBOSE_FETCH) {
            hasBunConfigVerboseFetch = true;
            continue;
        }
        if (auto idx = isProxyVar(name)) {
            hasProxyVar[*idx] = true;
            continue;
        }
        ASSERT(len > 0);
#if OS(WINDOWS)
        String idName = name.convertToASCIIUppercase();
#else
        String idName = name;
#endif
        Identifier identifier = Identifier::fromString(vm, idName);

        // CustomGetterSetter doesn't support indexed properties yet.
        // This causes strange issues when the environment variable name is an integer.
        if (chars[0] >= '0' && chars[0] <= '9') [[unlikely]] {
            if (auto index = parseIndex(identifier)) {
                ZigString valueString = { nullptr, 0 };
                ZigString nameStr = toZigString(name);
                if (Bun__getEnvValue(globalObject, &nameStr, &valueString)) {
                    JSValue value = jsString(vm, Zig::toStringCopy(valueString));
                    RETURN_IF_EXCEPTION(scope, {});
                    JSC::PropertyDescriptor desc(value, 0);
                    JSC::JSObject::defineOwnProperty(object, globalObject, Identifier::from(vm, *index), desc, false);
                    RETURN_IF_EXCEPTION(scope, {});
                }
                continue;
            }
        }

        // JSC::PropertyAttribute::CustomValue calls the getter ONCE (the first
        // time) and then sets it onto the object, subsequent calls to the
        // getter will not go through the getter and instead will just do the
        // property lookup.
        object->putDirectCustomAccessor(vm, identifier, cached_getter_setter, JSC::PropertyAttribute::CustomValue | 0);
    }

    unsigned int TZAttrs = JSC::PropertyAttribute::CustomAccessor | 0;
    if (!hasTZ) {
        TZAttrs |= JSC::PropertyAttribute::DontEnum;
    }
    object->putDirectCustomAccessor(
        vm,
        Identifier::fromString(vm, TZ), JSC::CustomGetterSetter::create(vm, jsTimeZoneEnvironmentVariableGetter, jsTimeZoneEnvironmentVariableSetter), TZAttrs);

    unsigned int NODE_TLS_REJECT_UNAUTHORIZED_Attrs = JSC::PropertyAttribute::CustomAccessor | 0;
    if (!hasNodeTLSRejectUnauthorized) {
        NODE_TLS_REJECT_UNAUTHORIZED_Attrs |= JSC::PropertyAttribute::DontEnum;
    }
    object->putDirectCustomAccessor(
        vm,
        Identifier::fromString(vm, NODE_TLS_REJECT_UNAUTHORIZED), JSC::CustomGetterSetter::create(vm, jsNodeTLSRejectUnauthorizedGetter, jsNodeTLSRejectUnauthorizedSetter), NODE_TLS_REJECT_UNAUTHORIZED_Attrs);

    unsigned int BUN_CONFIG_VERBOSE_FETCH_Attrs = JSC::PropertyAttribute::CustomAccessor | 0;
    if (!hasBunConfigVerboseFetch) {
        BUN_CONFIG_VERBOSE_FETCH_Attrs |= JSC::PropertyAttribute::DontEnum;
    }
    object->putDirectCustomAccessor(
        vm,
        Identifier::fromString(vm, BUN_CONFIG_VERBOSE_FETCH), JSC::CustomGetterSetter::create(vm, jsBunConfigVerboseFetchGetter, jsBunConfigVerboseFetchSetter), BUN_CONFIG_VERBOSE_FETCH_Attrs);

    for (size_t j = 0; j < proxyVarCount; j++) {
        if (!hasProxyVar[j]) continue;
        object->putDirectCustomAccessor(
            vm,
            Identifier::fromString(vm, proxyVarNames[j]),
            proxy_getter_setter,
            JSC::PropertyAttribute::CustomAccessor | 0);
    }

#if OS(WINDOWS)
    auto editWindowsEnvVar = JSC::JSFunction::create(vm, globalObject, 0, String("editWindowsEnvVar"_s), jsEditWindowsEnvVar, ImplementationVisibility::Public);

    JSC::JSFunction* getSourceEvent = JSC::JSFunction::create(vm, globalObject, processObjectInternalsWindowsEnvCodeGenerator(vm), globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    JSC::MarkedArgumentBuffer args;
    args.append(object);
    args.append(keyArray);
    args.append(editWindowsEnvVar);
    auto clientData = WebCore::clientData(vm);
    JSC::CallData callData = JSC::getCallData(getSourceEvent);
    NakedPtr<JSC::Exception> returnedException = nullptr;
    auto result = JSC::profiledCall(globalObject, JSC::ProfilingReason::API, getSourceEvent, callData, globalObject->globalThis(), args, returnedException);
    RETURN_IF_EXCEPTION(scope, {});

    if (returnedException) {
        throwException(globalObject, scope, returnedException.get());
        return jsUndefined();
    }

    RELEASE_AND_RETURN(scope, result);
#else
    RELEASE_AND_RETURN(scope, object);
#endif
}

JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject, WTF::HashMap<WTF::String, WTF::String>&& map)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto size = map.size();

    MarkedArgumentBuffer strings;
    strings.ensureCapacity(size);
    for (const auto& value : map.values()) {
        strings.append(jsString(vm, value));
    }

    auto* structure = JSEnvironmentVariableMap::createStructure(vm, globalObject, globalObject->objectPrototype());
    auto* object = JSEnvironmentVariableMap::create(vm, structure);

    bool hasNodeTLSRejectUnauthorized = false;
    String nodeTLSValue;
    size_t i = 0;
    for (auto k : map) {
        JSValue val = strings.at(i++);
        if (k.key == "NODE_TLS_REJECT_UNAUTHORIZED"_s) {
            hasNodeTLSRejectUnauthorized = true;
            nodeTLSValue = k.value;
            continue;
        }
        // They can have environment variables with numbers as keys.
        // So we must use putDirectMayBeIndex to handle that.
        object->putDirectMayBeIndex(globalObject, JSC::Identifier::fromString(vm, WTF::move(k.key)), val);
        RETURN_IF_EXCEPTION(scope, {});
    }

    unsigned int attrs = JSC::PropertyAttribute::CustomAccessor | 0;
    if (!hasNodeTLSRejectUnauthorized) {
        attrs |= JSC::PropertyAttribute::DontEnum;
    } else {
        const auto& privateName = NODE_TLS_REJECT_UNAUTHORIZED_PRIVATE_PROPERTY(vm);
        object->putDirect(vm, privateName, jsString(vm, nodeTLSValue), 0);
        if (nodeTLSValue == "0"_s || nodeTLSValue == "false"_s) {
            Bun__setTLSRejectUnauthorizedValue(0);
        } else {
            Bun__setTLSRejectUnauthorizedValue(1);
        }
    }
    object->putDirectCustomAccessor(
        vm,
        Identifier::fromString(vm, "NODE_TLS_REJECT_UNAUTHORIZED"_s),
        JSC::CustomGetterSetter::create(vm, jsNodeTLSRejectUnauthorizedGetter, jsNodeTLSRejectUnauthorizedSetter),
        attrs);

    RELEASE_AND_RETURN(scope, object);
}

JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject, Ref<SharedEnvStore>&& sharedStore)
{
    VM& vm = globalObject->vm();
    auto* structure = JSEnvironmentVariableMap::createStructure(vm, globalObject, globalObject->objectPrototype());
    return JSEnvironmentVariableMap::create(vm, structure, WTF::move(sharedStore));
}

void attachSharedEnvStore(JSC::JSObject* envObject, Ref<SharedEnvStore>&& sharedStore)
{
    if (envObject && envObject->inherits<JSEnvironmentVariableMap>()) {
        static_cast<JSEnvironmentVariableMap*>(envObject)->attachSharedStore(WTF::move(sharedStore));
    }
}
}
