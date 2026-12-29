#include "root.h"

#include "ErrorCode+List.h"
#include "JavaScriptCore/Error.h"
#include "JSMockFunction.h"
#include <JavaScriptCore/JSPromise.h>
#include "ZigGlobalObject.h"
#include <JavaScriptCore/InternalFunction.h>
#include <JavaScriptCore/Completion.h>
#include <JavaScriptCore/ObjectConstructor.h>
#include "ExtendedDOMClientIsoSubspaces.h"
#include "ExtendedDOMIsoSubspaces.h"
#include "BunClientData.h"
#include <JavaScriptCore/LazyProperty.h>
#include <JavaScriptCore/JSCJSValueInlines.h>
#include <JavaScriptCore/JSPromise.h>
#include <JavaScriptCore/JSPromiseConstructor.h>
#include <JavaScriptCore/LazyPropertyInlines.h>
#include <JavaScriptCore/VMTrapsInlines.h>
#include <JavaScriptCore/Weak.h>
#include <JavaScriptCore/GetterSetter.h>
#include <JavaScriptCore/WeakMapImpl.h>
#include <JavaScriptCore/WeakMapImplInlines.h>
#include <JavaScriptCore/FunctionPrototype.h>
#include <JavaScriptCore/DateInstance.h>
#include <JavaScriptCore/JSModuleEnvironment.h>
#include <JavaScriptCore/JSModuleNamespaceObject.h>
#include "BunPlugin.h"
#include "AsyncContextFrame.h"
#include "ErrorCode.h"
#include "NodeVM.h"
#include <JavaScriptCore/JSMap.h>
#include <wtf/text/MakeString.h>

BUN_DECLARE_HOST_FUNCTION(JSMock__jsNow);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsSetSystemTime);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsRestoreAllMocks);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsClearAllMocks);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsResetAllMocks);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsSpyOn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsJestSpyOn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsViSpyOn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsMockFn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsJestFn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsViFn);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsIsMockFunction);
BUN_DECLARE_HOST_FUNCTION(JSMock__jsMockObject);

static inline bool shouldUseDefineOwnProperty(JSC::JSObject* object)
{
    return object->type() == JSC::ProxyObjectType;
}

static inline void setSpyDataProperty(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSObject* object, const JSC::PropertyName& propertyKey, JSC::JSValue value, unsigned attributes, bool shouldThrow)
{
    if (shouldUseDefineOwnProperty(object)) {
        JSC::PropertyDescriptor desc;
        desc.setValue(value);
        desc.setWritable(!(attributes & JSC::PropertyAttribute::ReadOnly));
        desc.setEnumerable(!(attributes & JSC::PropertyAttribute::DontEnum));
        desc.setConfigurable(!(attributes & JSC::PropertyAttribute::DontDelete));
        object->methodTable()->defineOwnProperty(object, globalObject, propertyKey, desc, shouldThrow);
        return;
    }
    if (auto index = parseIndex(propertyKey)) {
        object->putDirectIndex(globalObject, *index, value, attributes, JSC::PutDirectIndexLikePutDirect);
    } else {
        object->putDirect(vm, propertyKey, value, attributes);
    }
}

static inline void setSpyAccessorProperty(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSObject* object, const JSC::PropertyName& propertyKey, JSC::JSObject* getter, JSC::JSObject* setter, unsigned attributes, bool shouldThrow)
{
    if (shouldUseDefineOwnProperty(object)) {
        JSC::PropertyDescriptor desc;
        desc.setGetter(getter ? JSValue(getter) : jsUndefined());
        desc.setSetter(setter ? JSValue(setter) : jsUndefined());
        desc.setEnumerable(!(attributes & JSC::PropertyAttribute::DontEnum));
        desc.setConfigurable(!(attributes & JSC::PropertyAttribute::DontDelete));
        object->methodTable()->defineOwnProperty(object, globalObject, propertyKey, desc, shouldThrow);
        return;
    }
    object->putDirectAccessor(globalObject, propertyKey, JSC::GetterSetter::create(vm, globalObject, getter, setter), attributes | JSC::PropertyAttribute::Accessor);
}

#define CHECK_IS_MOCK_FUNCTION(thisValue)                                                              \
    if (!thisObject) [[unlikely]] {                                                                    \
        scope.throwException(globalObject, createInvalidThisError(globalObject, thisValue, "Mock"_s)); \
        return {};                                                                                     \
    }

namespace Bun {

/**
 * intended to be used in an if statement as an abstraction over this double if statement
 *
 * if(jsValue) {
 *   if(auto value = jsDynamicCast(jsValue)) {
 *     ...
 *   }
 * }
 *
 * the reason this is needed is because jsDynamicCast will segfault if given a zero JSValue
 */
template<typename To>
inline To tryJSDynamicCast(JSValue from)
{
    if (!from) [[unlikely]]
        return nullptr;
    if (!from.isCell()) [[unlikely]]
        return nullptr;
    return dynamicDowncast<std::remove_pointer_t<To>>(from.asCell());
}

/**
 * intended to be used in an if statement as an abstraction over this double if statement
 *
 * if(jsValue) {
 *   if(auto value = jsDynamicCast(jsValue)) {
 *     ...
 *   }
 * }
 *
 * the reason this is needed is because jsDynamicCast will segfault if given a zero JSValue
 */
template<typename To, typename WriteBarrierT>
inline To tryJSDynamicCast(JSC::WriteBarrier<WriteBarrierT>& from)
{
    if (!from) [[unlikely]]
        return nullptr;

    return dynamicDowncast<std::remove_pointer_t<To>>(from.get());
}

JSC_DECLARE_HOST_FUNCTION(jsMockFunctionCall);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionConstruct);
JSC_DECLARE_CUSTOM_GETTER(jsMockFunctionGetter_protoImpl);
JSC_DECLARE_CUSTOM_GETTER(jsMockFunctionGetter_mock);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionGetter_mockGetLastCall);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionGetter_mockGetSettledResults);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionGetMockImplementation);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionGetMockName);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockClear);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockReset);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockRestore);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockImplementation);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockImplementationOnce);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockName);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockReturnThis);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockReturnValue);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockReturnValueOnce);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockResolvedValue);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockResolvedValueOnce);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockRejectedValue);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockRejectedValueOnce);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockThrow);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionMockThrowOnce);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionWithImplementationCleanup);
JSC_DECLARE_HOST_FUNCTION(jsMockFunctionWithImplementation);

uint64_t JSMockModule::s_nextInvocationId = 0;

// This is taken from JSWeakSet
// We only want to hold onto the list of active spies which haven't already been collected
// So we use a WeakSet
// Unlike using WeakSet from JS, we are able to iterate through the WeakSet.
class ActiveSpySet final : public WeakMapImpl<WeakMapBucket<WeakMapBucketDataKey>> {
public:
    using Base = WeakMapImpl<WeakMapBucket<WeakMapBucketDataKey>>;

    DECLARE_EXPORT_INFO;

    static Structure* createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
    {
        return Structure::create(vm, globalObject, prototype, TypeInfo(JSWeakSetType, StructureFlags), info());
    }

    static ActiveSpySet* create(VM& vm, Structure* structure)
    {
        ActiveSpySet* instance = new (NotNull, allocateCell<ActiveSpySet>(vm)) ActiveSpySet(vm, structure);
        instance->finishCreation(vm);
        return instance;
    }

private:
    ActiveSpySet(VM& vm, Structure* structure)
        : Base(vm, structure)
    {
    }
};

static_assert(std::is_final<ActiveSpySet>::value, "Required for JSType based casting");
const ClassInfo ActiveSpySet::s_info = { "ActiveSpySet"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(ActiveSpySet) };

class JSMockImplementation final : public JSNonFinalObject {
public:
    enum class Kind : uint8_t {
        Call,
        ReturnValue,
        ReturnThis,
        RejectedValue,
        Throw,
    };

    static JSMockImplementation* create(JSC::JSGlobalObject* globalObject, JSC::Structure* structure, Kind kind, JSC::JSValue heldValue, bool isOnce)
    {
        auto& vm = JSC::getVM(globalObject);
        JSMockImplementation* impl = new (NotNull, allocateCell<JSMockImplementation>(vm)) JSMockImplementation(vm, structure, kind, heldValue, isOnce ? jsNumber(1) : jsUndefined());
        impl->finishCreation(vm);
        return impl;
    }

    using Base = JSC::JSNonFinalObject;
    static Structure* createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
    {
        return Structure::create(vm, globalObject, prototype, TypeInfo(JSC::ObjectType, StructureFlags), info());
    }
    template<typename, JSC::SubspaceAccess mode> static JSC::GCClient::IsoSubspace* subspaceFor(JSC::VM& vm)
    {
        if constexpr (mode == JSC::SubspaceAccess::Concurrently)
            return nullptr;
        return WebCore::subspaceForImpl<JSMockImplementation, UseCustomHeapCellType::No>(
            vm,
            [](auto& spaces) { return spaces.m_clientSubspaceForJSMockImplementation.get(); },
            [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForJSMockImplementation = std::forward<decltype(space)>(space); },
            [](auto& spaces) { return spaces.m_subspaceForJSMockImplementation.get(); },
            [](auto& spaces, auto&& space) { spaces.m_subspaceForJSMockImplementation = std::forward<decltype(space)>(space); });
    }

    // either a function or a return value, depends on kind
    mutable JSC::WriteBarrier<JSC::Unknown> underlyingValue;

    // a combination of a pointer to the next implementation and a flag indicating if this is a once implementation
    // - undefined            - no next value
    // - jsNumber(1)          - no next value + is a once implementation
    // - JSMockImplementation - next value + is a once implementation
    mutable JSC::WriteBarrier<JSC::Unknown> nextValueOrSentinel;
    // cached callable wrapper returned by getMockImplementation() for non-Call kinds
    mutable JSC::WriteBarrier<JSC::Unknown> cachedWrapper;

    DECLARE_EXPORT_INFO;
    DECLARE_VISIT_CHILDREN;

    Kind kind { Kind::ReturnValue };
    bool isImplicitUndefined { false };

    bool isOnce()
    {
        return !nextValueOrSentinel.get().isUndefined();
    }

    JSMockImplementation(JSC::VM& vm, JSC::Structure* structure, Kind kind, JSC::JSValue first, JSC::JSValue second)
        : Base(vm, structure)
        , underlyingValue(first, JSC::WriteBarrierEarlyInit)
        , nextValueOrSentinel(second, JSC::WriteBarrierEarlyInit)
        , kind(kind)
    {
    }

    void finishCreation(JSC::VM& vm)
    {
        Base::finishCreation(vm);
    }
};

template<typename Visitor>
void JSMockImplementation::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    JSMockImplementation* fn = uncheckedDowncast<JSMockImplementation>(cell);
    ASSERT_GC_OBJECT_INHERITS(fn, info());
    Base::visitChildren(fn, visitor);

    visitor.append(fn->underlyingValue);
    visitor.append(fn->nextValueOrSentinel);
    visitor.append(fn->cachedWrapper);
}

DEFINE_VISIT_CHILDREN(JSMockImplementation);

enum class CallbackKind : uint8_t {
    Call,
    GetterSetter,
};

const ClassInfo JSMockImplementation::s_info = { "MockImpl"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSMockImplementation) };

class JSMockFunction : public JSC::InternalFunction {
public:
    using Base = JSC::InternalFunction;
    static constexpr unsigned StructureFlags = Base::StructureFlags;

    enum class MockFlavor : uint8_t {
        Bun,
        Jest,
        Vitest,
    };

    static JSMockFunction* create(JSC::VM& vm, Zig::GlobalObject* globalObject, JSC::Structure* structure, CallbackKind kind = CallbackKind::Call)
    {
        JSMockFunction* function = new (NotNull, JSC::allocateCell<JSMockFunction>(vm)) JSMockFunction(vm, structure, kind);
        function->finishCreation(vm);

        // Do not forget to set the original name: https://github.com/oven-sh/bun/issues/8794
        function->m_originalName.set(vm, function, globalObject->commonStrings().mockedFunctionString(globalObject));

        JSObject* objectPrototype = globalObject->objectPrototype();
        JSObject* functionPrototype = JSC::constructEmptyObject(globalObject, objectPrototype);
        functionPrototype->putDirect(vm, vm.propertyNames->constructor, function, static_cast<unsigned>(JSC::PropertyAttribute::DontEnum));
        function->putDirect(vm, vm.propertyNames->prototype, functionPrototype, static_cast<unsigned>(JSC::PropertyAttribute::DontEnum | JSC::PropertyAttribute::DontDelete));
        function->m_defaultPrototype.set(vm, function, functionPrototype);
        function->m_expectedPrototypeParent.set(vm, function, objectPrototype);

        return function;
    }
    static Structure* createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
    {
        return Structure::create(vm, globalObject, prototype, TypeInfo(InternalFunctionType, StructureFlags), info());
    }

    DECLARE_INFO;

    DECLARE_VISIT_CHILDREN;
    template<typename Visitor> void visitAdditionalChildrenInGCThread(Visitor&);
    DECLARE_VISIT_OUTPUT_CONSTRAINTS;

    JSC::LazyProperty<JSMockFunction, JSObject> mock;
    // three pointers to implementation objects
    // head of the list, this one is run next
    mutable JSC::WriteBarrier<JSC::Unknown> implementation;
    // this contains the non-once implementation. there is only ever one of these
    mutable JSC::WriteBarrier<JSC::Unknown> fallbackImplmentation;
    // the last once implementation
    mutable JSC::WriteBarrier<JSC::Unknown> tail;
    // original implementation from spy. separate from `implementation` so restoration always works
    mutable JSC::WriteBarrier<JSC::Unknown> spyOriginal;
    // initial implementation from vi.fn(impl). separate node so pushImpl() cannot mutate it
    mutable JSC::WriteBarrier<JSC::Unknown> initialImplementation;
    mutable JSC::WriteBarrier<JSC::JSArray> calls;
    mutable JSC::WriteBarrier<JSC::JSArray> contexts;
    mutable JSC::WriteBarrier<JSC::JSArray> invocationCallOrder;
    mutable JSC::WriteBarrier<JSC::JSArray> instances;
    mutable JSC::WriteBarrier<JSC::JSArray> returnValues;
    mutable JSC::WriteBarrier<JSC::JSString> m_mockName;
    mutable JSC::WriteBarrier<JSC::JSString> m_defaultMockName;
    mutable JSC::WriteBarrier<JSC::JSObject> m_defaultPrototype;
    mutable JSC::WriteBarrier<JSC::JSObject> m_expectedPrototypeParent;
    MockFlavor m_flavor { MockFlavor::Bun };

    JSC::Weak<JSObject> spyTarget;
    JSC::Identifier spyIdentifier;
    unsigned spyAttributes = 0;

    static constexpr unsigned SpyAttributeESModuleNamespace = 1 << 30;
    static constexpr unsigned SpyAttributeAccessorGetter = 1 << 29;
    static constexpr unsigned SpyAttributeAccessorSetter = 1 << 28;
    static constexpr unsigned SpyAttributeInherited = 1 << 27;
    static constexpr unsigned SpyAttributeMask = SpyAttributeESModuleNamespace | SpyAttributeAccessorGetter | SpyAttributeAccessorSetter | SpyAttributeInherited;

    JSString* jsName()
    {
        return m_originalName.get();
    }

    JSString* getMockNameString() const
    {
        if (auto* name = m_mockName.get())
            return name;
        return m_originalName.get();
    }

    void initFlavorMockName(JSC::VM& vm, MockFlavor flavor, bool isSpy)
    {
        m_flavor = flavor;
        JSString* defaultName = nullptr;
        if (flavor == MockFlavor::Jest) {
            defaultName = jsString(vm, String("jest.fn()"_s));
        } else if (flavor == MockFlavor::Vitest) {
            defaultName = isSpy ? m_originalName.get() : jsString(vm, String("vi.fn()"_s));
        } else {
            defaultName = m_originalName.get();
        }
        if (defaultName) {
            m_defaultMockName.set(vm, this, defaultName);
            m_mockName.set(vm, this, defaultName);
        }
    }

    void setName(const WTF::String& name)
    {
        auto& vm = this->vm();
        auto* nameStr = jsString(vm, name);

        // Do not forget to set the original name: https://github.com/oven-sh/bun/issues/8794
        m_originalName.set(vm, this, nameStr);

        this->putDirect(vm, vm.propertyNames->name, nameStr, JSC::PropertyAttribute::DontEnum | JSC::PropertyAttribute::ReadOnly);
    }

    void copyNameAndLength(JSC::VM& vm, JSGlobalObject* global, JSC::JSValue value)
    {
        auto scope = DECLARE_THROW_SCOPE(vm);
        WTF::String nameToUse;
        if (auto* fn = dynamicDowncast<JSFunction>(value)) {
            nameToUse = fn->name(vm);
            JSValue lengthJSValue = fn->get(global, vm.propertyNames->length);
            RETURN_IF_EXCEPTION(scope, );
            if (lengthJSValue.isNumber()) {
                this->putDirect(vm, vm.propertyNames->length, (lengthJSValue), JSC::PropertyAttribute::DontEnum | JSC::PropertyAttribute::ReadOnly);
            }
        } else if (auto* fn = dynamicDowncast<JSMockFunction>(value)) {
            JSValue nameValue = fn->get(global, vm.propertyNames->name);
            RETURN_IF_EXCEPTION(scope, );
            nameToUse = nameValue.toWTFString(global);
            RETURN_IF_EXCEPTION(scope, );
        } else if (auto* fn = dynamicDowncast<InternalFunction>(value)) {
            nameToUse = fn->name();
        } else {
            nameToUse = "mockConstructor"_s;
        }
        this->setName(nameToUse);
    }

    void initMock()
    {
        mock.initLater(
            [](const JSC::LazyProperty<JSMockFunction, JSObject>::Initializer& init) {
                JSMockFunction* mock = init.owner;
                Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(mock->globalObject());
                auto& vm = JSC::getVM(globalObject);
                auto scope = DECLARE_THROW_SCOPE(vm);
                JSC::Structure* structure = globalObject->mockModule.mockObjectStructure.getInitializedOnMainThread(globalObject);
                JSObject* object = JSC::constructEmptyObject(init.vm, structure);
                object->putDirectOffset(init.vm, 0, mock->getCalls());
                RETURN_IF_EXCEPTION(scope, );
                object->putDirectOffset(init.vm, 1, mock->getContexts());
                RETURN_IF_EXCEPTION(scope, );
                object->putDirectOffset(init.vm, 2, mock->getInstances());
                RETURN_IF_EXCEPTION(scope, );
                object->putDirectOffset(init.vm, 3, mock->getReturnValues());
                RETURN_IF_EXCEPTION(scope, );
                object->putDirectOffset(init.vm, 4, mock->getInvocationCallOrder());
                RETURN_IF_EXCEPTION(scope, );
                init.set(object);
            });
    }

    void clear()
    {
        this->calls.clear();
        this->instances.clear();
        this->returnValues.clear();
        this->contexts.clear();
        this->invocationCallOrder.clear();

        if (this->mock.isInitialized()) {
            this->initMock();
        }
    }

    void reset();

    bool clearSpy()
    {
        this->reset();

        auto& vm = this->vm();
        auto* go = globalObject();
        auto scope = DECLARE_THROW_SCOPE(vm);

        if (auto* target = this->spyTarget.get()) {
            JSValue implValue = this->spyOriginal.get();
            if (!implValue) {
                implValue = jsUndefined();
            }

            // Reset the spy back to the original value.
            unsigned restoreAttributes = this->spyAttributes & ~(PropertyAttribute::CustomAccessorOrValue | SpyAttributeMask);
            if (this->spyAttributes & (SpyAttributeAccessorGetter | SpyAttributeAccessorSetter)) {
                bool isGetterSpy = (this->spyAttributes & SpyAttributeAccessorGetter) != 0;
                JSC::GetterSetter* originalGS = dynamicDowncast<JSC::GetterSetter>(implValue);
                JSC::PropertySlot currentSlot(target, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
                JSC::GetterSetter* currentGS = nullptr;
                if (target->getOwnPropertySlot(target, go, this->spyIdentifier, currentSlot) && currentSlot.isAccessor()) {
                    currentGS = currentSlot.getterSetter();
                }
                RETURN_IF_EXCEPTION(scope, false);
                if (this->spyAttributes & SpyAttributeInherited) {
                    JSObject* other = currentGS ? (isGetterSpy ? currentGS->setter() : currentGS->getter()) : nullptr;
                    JSObject* origOpposite = originalGS ? (isGetterSpy ? originalGS->setter() : originalGS->getter()) : nullptr;
                    if (other && other != this && other != origOpposite) {
                        JSObject* origSame = originalGS ? (isGetterSpy ? originalGS->getter() : originalGS->setter()) : nullptr;
                        JSObject* getter = isGetterSpy ? origSame : other;
                        JSObject* setter = isGetterSpy ? other : origSame;
                        setSpyAccessorProperty(vm, go, target, this->spyIdentifier, getter, setter, restoreAttributes, false);
                    } else {
                        JSC::DeletePropertySlot deleteSlot;
                        target->methodTable()->deleteProperty(target, go, this->spyIdentifier, deleteSlot);
                    }
                } else {
                    JSObject* origGetter = originalGS ? originalGS->getter() : nullptr;
                    JSObject* origSetter = originalGS ? originalGS->setter() : nullptr;
                    JSObject* curGetter = currentGS ? currentGS->getter() : origGetter;
                    JSObject* curSetter = currentGS ? currentGS->setter() : origSetter;
                    JSObject* getter = isGetterSpy ? origGetter : (curGetter ? curGetter : origGetter);
                    JSObject* setter = isGetterSpy ? (curSetter ? curSetter : origSetter) : origSetter;
                    setSpyAccessorProperty(vm, go, target, this->spyIdentifier, getter, setter, restoreAttributes, false);
                }
                RETURN_IF_EXCEPTION(scope, false);
                this->spyOriginal.clear();
            } else if (this->spyAttributes & SpyAttributeESModuleNamespace) {
                if (auto* moduleNamespaceObject = tryJSDynamicCast<JSModuleNamespaceObject*>(target)) {
                    moduleNamespaceObject->overrideExportValue(moduleNamespaceObject->globalObject(), this->spyIdentifier, implValue);
                }
            } else if (this->spyAttributes & SpyAttributeInherited) {
                JSC::DeletePropertySlot deleteSlot;
                target->methodTable()->deleteProperty(target, go, this->spyIdentifier, deleteSlot);
                RETURN_IF_EXCEPTION(scope, false);
            } else {
                setSpyDataProperty(vm, go, target, this->spyIdentifier, implValue, restoreAttributes, false);
                RETURN_IF_EXCEPTION(scope, false);
            }
        }

        this->spyTarget.clear();
        this->spyIdentifier = JSC::Identifier();
        this->spyAttributes = 0;
        return true;
    }

    JSArray* getCalls() const
    {
        JSArray* val = calls.get();
        if (!val) {
            val = JSC::constructEmptyArray(globalObject(), nullptr, 0);
            if (!val) ASSERT_PENDING_EXCEPTION(globalObject());
            if (!val) return {};
            this->calls.set(vm(), this, val);
        }
        return val;
    }
    JSArray* getContexts() const
    {
        JSArray* val = contexts.get();
        if (!val) {
            val = JSC::constructEmptyArray(globalObject(), nullptr, 0);
            if (!val) ASSERT_PENDING_EXCEPTION(globalObject());
            if (!val) return {};
            this->contexts.set(vm(), this, val);
        }
        return val;
    }
    JSArray* getInstances() const
    {
        JSArray* val = instances.get();
        if (!val) {
            val = JSC::constructEmptyArray(globalObject(), nullptr, 0);
            if (!val) ASSERT_PENDING_EXCEPTION(globalObject());
            if (!val) return {};
            this->instances.set(vm(), this, val);
        }
        return val;
    }
    JSArray* getReturnValues() const
    {
        JSArray* val = returnValues.get();
        if (!val) {
            val = JSC::constructEmptyArray(globalObject(), nullptr, 0);
            if (!val) ASSERT_PENDING_EXCEPTION(globalObject());
            if (!val) return {};
            this->returnValues.set(vm(), this, val);
        }
        return val;
    }
    JSArray* getInvocationCallOrder() const
    {
        JSArray* val = invocationCallOrder.get();
        if (!val) {
            val = JSC::constructEmptyArray(globalObject(), nullptr, 0);
            if (!val) ASSERT_PENDING_EXCEPTION(globalObject());
            if (!val) return {};
            this->invocationCallOrder.set(vm(), this, val);
        }
        return val;
    }

    template<typename, JSC::SubspaceAccess mode>
    static JSC::GCClient::IsoSubspace* subspaceFor(JSC::VM& vm)
    {
        if constexpr (mode == JSC::SubspaceAccess::Concurrently)
            return nullptr;
        return WebCore::subspaceForImpl<JSMockFunction, UseCustomHeapCellType::No>(
            vm,
            [](auto& spaces) { return spaces.m_clientSubspaceForJSMockFunction.get(); },
            [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForJSMockFunction = std::forward<decltype(space)>(space); },
            [](auto& spaces) { return spaces.m_subspaceForJSMockFunction.get(); },
            [](auto& spaces, auto&& space) { spaces.m_subspaceForJSMockFunction = std::forward<decltype(space)>(space); });
    }

    JSMockFunction(JSC::VM& vm, JSC::Structure* structure, CallbackKind wrapKind)
        : Base(vm, structure, jsMockFunctionCall, jsMockFunctionConstruct)
    {
        initMock();
    }
};

template<typename Visitor>
void JSMockFunction::visitAdditionalChildrenInGCThread(Visitor& visitor)
{
    JSMockFunction* fn = this;
    ASSERT_GC_OBJECT_INHERITS(fn, info());

    visitor.append(fn->implementation);
    visitor.append(fn->tail);
    visitor.append(fn->fallbackImplmentation);
    visitor.append(fn->calls);
    visitor.append(fn->contexts);
    visitor.append(fn->instances);
    visitor.append(fn->returnValues);
    visitor.append(fn->invocationCallOrder);
    visitor.append(fn->spyOriginal);
    visitor.append(fn->initialImplementation);
    visitor.append(fn->m_mockName);
    visitor.append(fn->m_defaultMockName);
    visitor.append(fn->m_defaultPrototype);
    visitor.append(fn->m_expectedPrototypeParent);
    fn->mock.visit(visitor);
}

template<typename Visitor>
void JSMockFunction::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    JSMockFunction* fn = uncheckedDowncast<JSMockFunction>(cell);
    ASSERT_GC_OBJECT_INHERITS(fn, info());
    Base::visitChildren(fn, visitor);
    fn->visitAdditionalChildrenInGCThread<Visitor>(visitor);
}

template<typename Visitor>
void JSMockFunction::visitOutputConstraintsImpl(JSCell* cell, Visitor& visitor)
{
    JSMockFunction* thisObject = uncheckedDowncast<JSMockFunction>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    thisObject->visitAdditionalChildrenInGCThread<Visitor>(visitor);
}

DEFINE_VISIT_CHILDREN(JSMockFunction);
DEFINE_VISIT_ADDITIONAL_CHILDREN_IN_GC_THREAD(JSMockFunction);
DEFINE_VISIT_OUTPUT_CONSTRAINTS(JSMockFunction);

static bool canUpdateMockPrototype(JSMockFunction* fn, JSObject* mockProtoObj)
{
    JSObject* defaultProto = fn->m_defaultPrototype.get();
    if (!defaultProto || mockProtoObj != defaultProto)
        return false;
    JSObject* expectedParent = fn->m_expectedPrototypeParent.get();
    return expectedParent && mockProtoObj->getPrototypeDirect() == JSValue(expectedParent);
}

static void syncMockPrototype(JSMockFunction* fn, Zig::GlobalObject* globalObject, JSC::VM& vm, JSMockImplementation::Kind kind, JSValue value)
{
    if (kind != JSMockImplementation::Kind::Call || !value.isObject()) {
        return;
    }
    if (JSC::getConstructData(value).type == JSC::CallData::Type::None) {
        return;
    }
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSObject* implObj = value.getObject();
    JSValue implProto = implObj->get(globalObject, vm.propertyNames->prototype);
    if (!scope.exception() && implProto.isObject()) {
        JSValue mockProto = fn->get(globalObject, vm.propertyNames->prototype);
        if (!scope.exception() && mockProto.isObject()) {
            JSObject* mockProtoObj = mockProto.getObject();
            JSObject* implProtoObj = implProto.getObject();
            if (mockProtoObj != implProtoObj && canUpdateMockPrototype(fn, mockProtoObj)) {
                (void)mockProtoObj->setPrototype(vm, globalObject, implProtoObj);
                fn->m_expectedPrototypeParent.set(vm, fn, implProtoObj);
            }
        }
    }
    (void)scope.tryClearException();
}

static void syncMockPrototypeForCurrentImpl(JSMockFunction* fn, Zig::GlobalObject* globalObject, JSC::VM& vm)
{
    if (auto* impl = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->implementation)) {
        syncMockPrototype(fn, globalObject, vm, impl->kind, impl->underlyingValue.get());
        return;
    }
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue mockProto = fn->get(globalObject, vm.propertyNames->prototype);
    if (!scope.exception() && mockProto.isObject()) {
        JSObject* mockProtoObj = mockProto.getObject();
        if (canUpdateMockPrototype(fn, mockProtoObj)) {
            (void)mockProtoObj->setPrototype(vm, globalObject, globalObject->objectPrototype());
            fn->m_expectedPrototypeParent.set(vm, fn, globalObject->objectPrototype());
        }
    }
    (void)scope.tryClearException();
}

static void pushImpl(JSMockFunction* fn, JSGlobalObject* jsGlobalObject, JSMockImplementation::Kind kind, JSValue value, bool isImplicitUndefined = false)
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(jsGlobalObject);
    auto& vm = JSC::getVM(globalObject);

    syncMockPrototype(fn, globalObject, vm, kind, value);

    if (auto* current = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->fallbackImplmentation)) {
        current->underlyingValue.set(vm, current, value);
        current->kind = kind;
        current->isImplicitUndefined = isImplicitUndefined;
        current->cachedWrapper.clear();
        return;
    }

    JSMockImplementation* impl = JSMockImplementation::create(globalObject, globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject), kind, value, false);
    impl->isImplicitUndefined = isImplicitUndefined;
    fn->fallbackImplmentation.set(vm, fn, impl);
    if (auto* tail = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->tail)) {
        tail->nextValueOrSentinel.set(vm, tail, impl);
    } else {
        fn->implementation.set(vm, fn, impl);
    }
}

void JSMockFunction::reset()
{
    this->clear();
    this->implementation.clear();
    this->fallbackImplmentation.clear();
    this->tail.clear();
    if (this->m_flavor == MockFlavor::Jest || this->m_flavor == MockFlavor::Vitest) {
        if (auto* defaultName = this->m_defaultMockName.get()) {
            this->m_mockName.set(this->vm(), this, defaultName);
        }
    }

    if (auto* initial = tryJSDynamicCast<JSMockImplementation*, Unknown>(this->initialImplementation)) {
        auto* go = globalObject();
        auto& vm = this->vm();
        syncMockPrototype(this, uncheckedDowncast<Zig::GlobalObject>(go), vm, initial->kind, initial->underlyingValue.get());
        if (!this->implementation && !this->fallbackImplmentation) {
            pushImpl(this, go, initial->kind, initial->underlyingValue.get());
        }
    } else {
        auto* go = globalObject();
        auto& vm = this->vm();
        auto scope = DECLARE_THROW_SCOPE(vm);
        JSValue mockProto = this->get(go, vm.propertyNames->prototype);
        if (!scope.exception() && mockProto.isObject()) {
            JSObject* mockProtoObj = mockProto.getObject();
            if (canUpdateMockPrototype(this, mockProtoObj)) {
                (void)mockProtoObj->setPrototype(vm, go, go->objectPrototype());
                this->m_expectedPrototypeParent.set(vm, this, go->objectPrototype());
            }
        }
        (void)scope.tryClearException();
    }
}

static void pushImplOnce(JSMockFunction* fn, JSGlobalObject* jsGlobalObject, JSMockImplementation::Kind kind, JSValue value, bool isImplicitUndefined = false)
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(jsGlobalObject);
    auto& vm = JSC::getVM(globalObject);

    syncMockPrototype(fn, globalObject, vm, kind, value);

    JSMockImplementation* impl = JSMockImplementation::create(globalObject, globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject), kind, value, true);
    impl->isImplicitUndefined = isImplicitUndefined;

    if (!fn->implementation) {
        fn->implementation.set(vm, fn, impl);
    }
    if (auto* tail = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->tail)) {
        tail->nextValueOrSentinel.set(vm, tail, impl);
    } else {
        fn->implementation.set(vm, fn, impl);
    }
    if (auto fallback = fn->fallbackImplmentation.get()) {
        impl->nextValueOrSentinel.set(vm, impl, fallback);
    }
    fn->tail.set(vm, fn, impl);
}

class JSMockFunctionPrototype final : public JSC::JSNonFinalObject {
public:
    using Base = JSC::JSNonFinalObject;

    static JSMockFunctionPrototype* create(JSC::VM& vm, JSGlobalObject* globalObject, JSC::Structure* structure)
    {
        JSMockFunctionPrototype* ptr = new (NotNull, JSC::allocateCell<JSMockFunctionPrototype>(vm)) JSMockFunctionPrototype(vm, globalObject, structure);
        ptr->finishCreation(vm, globalObject);
        return ptr;
    }

    DECLARE_INFO;
    template<typename CellType, JSC::SubspaceAccess>
    static JSC::GCClient::IsoSubspace* subspaceFor(JSC::VM& vm)
    {
        STATIC_ASSERT_ISO_SUBSPACE_SHARABLE(JSMockFunctionPrototype, Base);
        return &vm.plainObjectSpace();
    }
    static JSC::Structure* createStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSValue prototype)
    {
        return JSC::Structure::create(vm, globalObject, prototype, JSC::TypeInfo(JSC::ObjectType, StructureFlags), info());
    }

private:
    JSMockFunctionPrototype(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::Structure* structure)
        : Base(vm, structure)
    {
    }

    void finishCreation(JSC::VM&, JSC::JSGlobalObject*);
};

static const HashTableValue JSMockFunctionPrototypeTableValues[] = {
    { "mock"_s, static_cast<unsigned>(JSC::PropertyAttribute::ReadOnly | JSC::PropertyAttribute::CustomAccessor | JSC::PropertyAttribute::DOMAttribute | PropertyAttribute::DontDelete), NoIntrinsic, { HashTableValue::GetterSetterType, jsMockFunctionGetter_mock, 0 } },
    { "_protoImpl"_s, static_cast<unsigned>(JSC::PropertyAttribute::ReadOnly | JSC::PropertyAttribute::CustomAccessor | JSC::PropertyAttribute::DOMAttribute | PropertyAttribute::DontDelete), NoIntrinsic, { HashTableValue::GetterSetterType, jsMockFunctionGetter_protoImpl, 0 } },
    { "getMockImplementation"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionGetMockImplementation, 0 } },
    { "getMockName"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionGetMockName, 0 } },
    { "mockClear"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockClear, 0 } },
    { "mockReset"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockReset, 0 } },
    { "mockRestore"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockRestore, 0 } },
    { "mockImplementation"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockImplementation, 1 } },
    { "mockImplementationOnce"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockImplementationOnce, 1 } },
    { "withImplementation"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionWithImplementation, 1 } },
    { "mockName"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockName, 1 } },
    { "mockReturnThis"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockReturnThis, 1 } },
    { "mockReturnValue"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockReturnValue, 1 } },
    { "mockReturnValueOnce"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockReturnValueOnce, 1 } },
    { "mockResolvedValue"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockResolvedValue, 1 } },
    { "mockResolvedValueOnce"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockResolvedValueOnce, 1 } },
    { "mockRejectedValue"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockRejectedValue, 1 } },
    { "mockRejectedValueOnce"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockRejectedValueOnce, 1 } },
    { "mockThrow"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockThrow, 1 } },
    { "mockThrowOnce"_s, static_cast<unsigned>(JSC::PropertyAttribute::Function | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly), NoIntrinsic, { HashTableValue::NativeFunctionType, jsMockFunctionMockThrowOnce, 1 } },
};

const ClassInfo JSMockFunction::s_info = { "Mock"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSMockFunction) };

class SpyWeakHandleOwner final : public JSC::WeakHandleOwner {
public:
    FinalizeResult finalize(JSC::Handle<JSC::Unknown>, void* context) final { return FinalizeResult::KeepImpl; }
};

static SpyWeakHandleOwner& weakValueHandleOwner()
{
    static NeverDestroyed<SpyWeakHandleOwner> jscWeakValueHandleOwner;
    return jscWeakValueHandleOwner;
}

const ClassInfo JSMockFunctionPrototype::s_info = { "Mock"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSMockFunctionPrototype) };

extern "C" void JSMock__resetSpies(Zig::GlobalObject* globalObject)
{
    if (!globalObject->mockModule.activeSpies) {
        return;
    }
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto spiesValue = globalObject->mockModule.activeSpies.get();

    ActiveSpySet* activeSpies = uncheckedDowncast<ActiveSpySet>(spiesValue);
    MarkedArgumentBuffer active;
    activeSpies->takeSnapshot(active);
    size_t size = active.size();
    JSC::Exception* firstException = nullptr;

    for (size_t i = 0; i < size; ++i) {
        JSValue spy = active.at(i);
        if (!spy.isObject())
            continue;

        auto* spyObject = uncheckedDowncast<JSMockFunction>(spy);
        if (spyObject->clearSpy()) {
            activeSpies->remove(spyObject);
        } else if (scope.exception()) {
            if (!firstException)
                firstException = scope.exception();
            (void)scope.tryClearException();
        }
    }
    if (firstException) {
        throwException(globalObject, scope, firstException);
    }
}

extern "C" void JSMock__clearAllMocks(Zig::GlobalObject* globalObject)
{
    if (!globalObject->mockModule.activeMocks) {
        return;
    }
    auto spiesValue = globalObject->mockModule.activeMocks.get();

    ActiveSpySet* activeSpies = uncheckedDowncast<ActiveSpySet>(spiesValue);
    MarkedArgumentBuffer active;
    activeSpies->takeSnapshot(active);
    size_t size = active.size();

    for (size_t i = 0; i < size; ++i) {
        JSValue spy = active.at(i);
        if (!spy.isObject())
            continue;

        auto* spyObject = uncheckedDowncast<JSMockFunction>(spy);
        // seems similar to what we do in JSMock__resetSpies,
        // but we actually only clear calls, context, instances and results
        spyObject->clear();
    }
}

JSMockModule JSMockModule::create(JSC::JSGlobalObject* globalObject)
{
    JSMockModule mock;
    mock.mockFunctionStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            auto& vm = init.vm;
            auto* prototype = JSMockFunctionPrototype::create(vm, init.owner, JSMockFunctionPrototype::createStructure(vm, init.owner, init.owner->functionPrototype()));
            auto* structure = JSMockFunction::createStructure(vm, init.owner, prototype);
            init.set(structure);
        });
    mock.mockResultStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(init.owner);
            JSC::Structure* structure = globalObject->structureCache().emptyObjectStructureForPrototype(
                globalObject,
                globalObject->objectPrototype(),
                2);
            JSC::PropertyOffset offset;

            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "type"_s),
                0,
                offset);

            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "value"_s),

                0,
                offset);

            init.set(structure);
        });
    mock.activeSpySetStructure.initLater([](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
        Structure* implementation = ActiveSpySet::createStructure(init.vm, init.owner, jsNull());
        init.set(implementation);
    });

    mock.mockModuleStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            Structure* implementation = createModuleMockStructure(init.vm, init.owner, jsNull());
            init.set(implementation);
        });

    mock.mockImplementationStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            Structure* implementation = JSMockImplementation::createStructure(init.vm, init.owner, jsNull());
            init.set(implementation);
        });
    mock.mockObjectStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(init.owner);

            auto* prototype = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype());
            // `putDirectCustomAccessor` doesn't pass the `this` value as expected. unfortunatly we
            // need to use a JSFunction for the getter and assign it via `putDirectAccessor` instead.
            prototype->putDirectAccessor(
                globalObject,
                JSC::Identifier::fromString(init.vm, "lastCall"_s),
                JSC::GetterSetter::create(
                    init.vm,
                    globalObject,
                    JSC::JSFunction::create(init.vm, init.owner, 0, "lastCall"_s, jsMockFunctionGetter_mockGetLastCall, ImplementationVisibility::Public),
                    jsUndefined()),
                JSC::PropertyAttribute::Accessor | JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly);
            prototype->putDirectAccessor(
                globalObject,
                JSC::Identifier::fromString(init.vm, "settledResults"_s),
                JSC::GetterSetter::create(
                    init.vm,
                    globalObject,
                    JSC::JSFunction::create(init.vm, init.owner, 0, "settledResults"_s, jsMockFunctionGetter_mockGetSettledResults, ImplementationVisibility::Public),
                    jsUndefined()),
                JSC::PropertyAttribute::Accessor | JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly);

            JSC::Structure* structure
                = globalObject->structureCache().emptyObjectStructureForPrototype(
                    globalObject,
                    prototype,
                    5);
            JSC::PropertyOffset offset;
            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "calls"_s),
                JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly,
                offset);
            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "contexts"_s),
                JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly,
                offset);
            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "instances"_s),
                JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly,
                offset);
            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "results"_s),
                JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly,
                offset);
            structure = structure->addPropertyTransition(
                init.vm,
                structure,
                JSC::Identifier::fromString(init.vm, "invocationCallOrder"_s),
                JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::ReadOnly,
                offset);

            init.set(structure);
        });
    mock.withImplementationCleanupFunction.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSFunction>::Initializer& init) {
            init.set(JSC::JSFunction::create(init.vm, init.owner, 2, String(), jsMockFunctionWithImplementationCleanup, ImplementationVisibility::Public));
        });
    mock.mockWithImplementationCleanupDataStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(Bun::MockWithImplementationCleanupData::createStructure(init.vm, init.owner, init.owner->objectPrototype()));
        });
    return mock;
}

template<typename Visitor> void JSMockModule::visit(Visitor& visitor)
{
#define VISIT_JSMOCKMODULE_GC_MEMBER(T, name) \
    name.visit(visitor);
    FOR_EACH_JSMOCKMODULE_GC_MEMBER(VISIT_JSMOCKMODULE_GC_MEMBER)
#undef VISIT_JSMOCKMODULE_GC_MEMBER
    visitor.append(activeSpies);
    visitor.append(activeMocks);
    visitor.append(dynamicImports);
}

template void JSMockModule::visit(JSC::AbstractSlotVisitor&);
template void JSMockModule::visit(JSC::SlotVisitor&);

extern Structure* createMockResultStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject)
{
    JSC::Structure* structure = globalObject->structureCache().emptyObjectStructureForPrototype(
        globalObject,
        globalObject->objectPrototype(),
        2);
    JSC::PropertyOffset offset;

    structure = structure->addPropertyTransition(
        vm,
        structure,
        vm.propertyNames->type,
        0,
        offset);

    structure = structure->addPropertyTransition(
        vm,
        structure,
        vm.propertyNames->value,
        0, offset);
    return structure;
}

static JSValue createMockResult(JSC::VM& vm, Zig::GlobalObject* globalObject, const WTF::String& type, JSC::JSValue value)
{
    JSC::Structure* structure = globalObject->mockModule.mockResultStructure.getInitializedOnMainThread(globalObject);

    JSC::JSObject* result = JSC::constructEmptyObject(vm, structure);
    result->putDirectOffset(vm, 0, jsString(vm, type));
    result->putDirectOffset(vm, 1, value);
    return result;
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionCall, (JSGlobalObject * lexicalGlobalObject, CallFrame* callframe))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    JSMockFunction* fn = dynamicDowncast<JSMockFunction>(callframe->jsCallee());
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (!fn) [[unlikely]] {
        throwTypeError(globalObject, scope, "Expected callee to be mock function"_s);
        return {};
    }

    JSC::ArgList args = JSC::ArgList(callframe);
    JSValue thisValue = callframe->thisValue().toThis(globalObject, ECMAMode::strict());
    JSC::JSArray* argumentsArray = nullptr;
    {
        JSC::ObjectInitializationScope object(vm);
        argumentsArray = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            callframe->argumentCount());
        for (size_t i = 0; i < args.size(); i++) {
            argumentsArray->initializeIndex(object, i, args.at(i));
        }
    }

    JSC::JSArray* calls = fn->calls.get();
    if (calls) {
        calls->push(globalObject, argumentsArray);
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        calls = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        calls->initializeIndex(object, 0, argumentsArray);
        fn->calls.set(vm, fn, calls);
    }

    JSC::JSArray* contexts = fn->contexts.get();
    if (contexts) {
        contexts->push(globalObject, thisValue);
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        contexts = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        contexts->initializeIndex(object, 0, thisValue);
        fn->contexts.set(vm, fn, contexts);
    }

    auto invocationId = JSMockModule::nextInvocationId();
    JSC::JSArray* invocationCallOrder = fn->invocationCallOrder.get();
    if (invocationCallOrder) {
        invocationCallOrder->push(globalObject, jsNumber(invocationId));
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        invocationCallOrder = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        invocationCallOrder->initializeIndex(object, 0, jsNumber(invocationId));
        fn->invocationCallOrder.set(vm, fn, invocationCallOrder);
    }

    unsigned int returnValueIndex = 0;
    auto setReturnValue = [&](JSC::JSValue value) -> bool {
        if (auto* returnValuesArray = fn->returnValues.get()) {
            returnValuesArray->push(globalObject, value);
            RETURN_IF_EXCEPTION(scope, false);
            returnValueIndex = returnValuesArray->length() - 1;
        } else {
            JSC::ObjectInitializationScope object(vm);
            returnValuesArray = JSC::JSArray::tryCreateUninitializedRestricted(
                object,
                globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
                1);
            returnValuesArray->initializeIndex(object, 0, value);
            fn->returnValues.set(vm, fn, returnValuesArray);
        }
        return true;
    };

    if (auto* impl = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->implementation)) {
        if (impl->isOnce()) {
            auto next = impl->nextValueOrSentinel.get();
            fn->implementation.set(vm, fn, next);
            if (next.isNumber() || !dynamicDowncast<JSMockImplementation>(next)->isOnce()) {
                fn->tail.clear();
            }
            syncMockPrototypeForCurrentImpl(fn, globalObject, vm);
        }

        switch (impl->kind) {
        case JSMockImplementation::Kind::Call: {
            JSValue result = impl->underlyingValue.get();
            JSC::CallData callData = JSC::getCallData(result);
            if (callData.type == JSC::CallData::Type::None) [[unlikely]] {
                throwTypeError(globalObject, scope, "Expected mock implementation to be callable"_s);
                return {};
            }

            if (!setReturnValue(createMockResult(vm, globalObject, "incomplete"_s, jsUndefined()))) {
                return {};
            }

            auto topExceptionScope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

            JSValue returnValue = Bun::call(globalObject, result, callData, thisValue, args);

            if (auto* exc = topExceptionScope.exception()) {
                if (auto* returnValuesArray = fn->returnValues.get()) {
                    returnValuesArray->putDirectIndex(globalObject, returnValueIndex, createMockResult(vm, globalObject, "throw"_s, exc->value()));
                    fn->returnValues.set(vm, fn, returnValuesArray);
                    (void)topExceptionScope.tryClearException();
                    JSC::throwException(globalObject, scope, exc);
                    return {};
                }
            }

            if (!returnValue) [[unlikely]] {
                returnValue = jsUndefined();
            }

            if (auto* returnValuesArray = fn->returnValues.get()) {
                returnValuesArray->putDirectIndex(globalObject, returnValueIndex, createMockResult(vm, globalObject, "return"_s, returnValue));
                fn->returnValues.set(vm, fn, returnValuesArray);
            }

            return JSValue::encode(returnValue);
        }
        case JSMockImplementation::Kind::ReturnValue: {
            JSValue returnValue = impl->underlyingValue.get();
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, returnValue))) {
                return {};
            }
            return JSValue::encode(returnValue);
        }
        case JSMockImplementation::Kind::ReturnThis: {
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, thisValue))) {
                return {};
            }
            return JSValue::encode(thisValue);
        }
        case JSMockImplementation::Kind::RejectedValue: {
            JSValue rejectedPromise = JSC::JSPromise::rejectedPromise(globalObject, impl->underlyingValue.get());
            RETURN_IF_EXCEPTION(scope, {});
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, rejectedPromise))) {
                return {};
            }
            return JSValue::encode(rejectedPromise);
        }
        case JSMockImplementation::Kind::Throw: {
            JSValue thrown = impl->underlyingValue.get();
            if (!setReturnValue(createMockResult(vm, globalObject, "throw"_s, thrown))) {
                return {};
            }
            JSC::throwException(globalObject, scope, thrown);
            return {};
        }
        default: {
            RELEASE_ASSERT_NOT_REACHED();
        }
        }
    }

    if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, jsUndefined()))) {
        return {};
    }
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionConstruct, (JSGlobalObject * lexicalGlobalObject, CallFrame* callframe))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSMockFunction* fn = dynamicDowncast<JSMockFunction>(callframe->jsCallee());
    if (!fn) [[unlikely]] {
        throwTypeError(globalObject, scope, "Expected callee to be mock function"_s);
        return {};
    }

    JSValue newTargetValue = callframe->newTarget();
    JSObject* newTarget = newTargetValue.isObject() ? newTargetValue.getObject() : static_cast<JSObject*>(fn);
    JSValue protoValue = newTarget->get(globalObject, vm.propertyNames->prototype);
    RETURN_IF_EXCEPTION(scope, {});
    JSObject* proto = protoValue.isObject() ? protoValue.getObject() : globalObject->objectPrototype();
    JSObject* instance = JSC::constructEmptyObject(globalObject, proto);
    RETURN_IF_EXCEPTION(scope, {});

    JSC::ArgList args = JSC::ArgList(callframe);
    JSC::JSArray* argumentsArray = nullptr;
    {
        JSC::ObjectInitializationScope object(vm);
        argumentsArray = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            callframe->argumentCount());
        for (size_t i = 0; i < args.size(); i++) {
            argumentsArray->initializeIndex(object, i, args.at(i));
        }
    }

    if (auto* calls = fn->calls.get()) {
        calls->push(globalObject, argumentsArray);
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        calls = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        calls->initializeIndex(object, 0, argumentsArray);
        fn->calls.set(vm, fn, calls);
    }

    if (auto* contexts = fn->contexts.get()) {
        contexts->push(globalObject, instance);
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        contexts = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        contexts->initializeIndex(object, 0, instance);
        fn->contexts.set(vm, fn, contexts);
    }

    unsigned int instanceIndex = 0;
    if (auto* instances = fn->instances.get()) {
        instanceIndex = instances->length();
        instances->push(globalObject, instance);
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        instances = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        instances->initializeIndex(object, 0, instance);
        fn->instances.set(vm, fn, instances);
    }

    auto invocationId = JSMockModule::nextInvocationId();
    if (auto* invocationCallOrder = fn->invocationCallOrder.get()) {
        invocationCallOrder->push(globalObject, jsNumber(invocationId));
        RETURN_IF_EXCEPTION(scope, {});
    } else {
        JSC::ObjectInitializationScope object(vm);
        invocationCallOrder = JSC::JSArray::tryCreateUninitializedRestricted(
            object,
            globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
            1);
        invocationCallOrder->initializeIndex(object, 0, jsNumber(invocationId));
        fn->invocationCallOrder.set(vm, fn, invocationCallOrder);
    }

    unsigned int returnValueIndex = 0;
    auto setReturnValue = [&](JSC::JSValue value) -> bool {
        if (auto* returnValuesArray = fn->returnValues.get()) {
            returnValuesArray->push(globalObject, value);
            RETURN_IF_EXCEPTION(scope, false);
            returnValueIndex = returnValuesArray->length() - 1;
        } else {
            JSC::ObjectInitializationScope object(vm);
            returnValuesArray = JSC::JSArray::tryCreateUninitializedRestricted(
                object,
                globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
                1);
            returnValuesArray->initializeIndex(object, 0, value);
            fn->returnValues.set(vm, fn, returnValuesArray);
        }
        return true;
    };

    if (auto* impl = tryJSDynamicCast<JSMockImplementation*, Unknown>(fn->implementation)) {
        if (impl->isOnce()) {
            auto next = impl->nextValueOrSentinel.get();
            fn->implementation.set(vm, fn, next);
            if (next.isNumber() || !dynamicDowncast<JSMockImplementation>(next)->isOnce()) {
                fn->tail.clear();
            }
            syncMockPrototypeForCurrentImpl(fn, globalObject, vm);
        }

        switch (impl->kind) {
        case JSMockImplementation::Kind::Call: {
            JSValue result = impl->underlyingValue.get();
            JSC::CallData callData = JSC::getCallData(result);
            if (callData.type == JSC::CallData::Type::None) [[unlikely]] {
                throwTypeError(globalObject, scope, "Expected mock implementation to be callable"_s);
                return {};
            }

            if (!setReturnValue(createMockResult(vm, globalObject, "incomplete"_s, jsUndefined()))) {
                return {};
            }

            auto topExceptionScope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
            JSC::CallData constructData = JSC::getConstructData(result);
            JSValue returnValue;
            if (constructData.type != JSC::CallData::Type::None) {
                returnValue = JSC::construct(globalObject, result, constructData, args, newTargetValue);
            } else {
                returnValue = Bun::call(globalObject, result, callData, instance, args);
            }

            if (auto* exc = topExceptionScope.exception()) {
                if (auto* instances = fn->instances.get()) {
                    instances->putDirectIndex(globalObject, instanceIndex, jsUndefined());
                }
                if (auto* contexts = fn->contexts.get()) {
                    contexts->putDirectIndex(globalObject, instanceIndex, jsUndefined());
                }
                if (auto* returnValuesArray = fn->returnValues.get()) {
                    returnValuesArray->putDirectIndex(globalObject, returnValueIndex, createMockResult(vm, globalObject, "throw"_s, exc->value()));
                    fn->returnValues.set(vm, fn, returnValuesArray);
                    (void)topExceptionScope.tryClearException();
                    JSC::throwException(globalObject, scope, exc);
                    return {};
                }
            }

            if (!returnValue) [[unlikely]] {
                returnValue = jsUndefined();
            }

            JSValue finalValue = returnValue.isObject() ? returnValue : JSValue(instance);
            if (constructData.type != JSC::CallData::Type::None) {
                if (auto* instances = fn->instances.get()) {
                    instances->putDirectIndex(globalObject, instanceIndex, finalValue);
                }
                if (auto* contexts = fn->contexts.get()) {
                    contexts->putDirectIndex(globalObject, instanceIndex, finalValue);
                }
            }
            if (auto* returnValuesArray = fn->returnValues.get()) {
                returnValuesArray->putDirectIndex(globalObject, returnValueIndex, createMockResult(vm, globalObject, "return"_s, finalValue));
                fn->returnValues.set(vm, fn, returnValuesArray);
            }

            return JSValue::encode(finalValue);
        }
        case JSMockImplementation::Kind::ReturnValue: {
            JSValue returnValue = impl->underlyingValue.get();
            JSValue finalValue = returnValue.isObject() ? returnValue : JSValue(instance);
            if (auto* instances = fn->instances.get()) {
                instances->putDirectIndex(globalObject, instanceIndex, finalValue);
            }
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, finalValue))) {
                return {};
            }
            return JSValue::encode(finalValue);
        }
        case JSMockImplementation::Kind::ReturnThis: {
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, instance))) {
                return {};
            }
            return JSValue::encode(instance);
        }
        case JSMockImplementation::Kind::RejectedValue: {
            JSValue rejectedPromise = JSC::JSPromise::rejectedPromise(globalObject, impl->underlyingValue.get());
            RETURN_IF_EXCEPTION(scope, {});
            if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, rejectedPromise))) {
                return {};
            }
            return JSValue::encode(rejectedPromise);
        }
        case JSMockImplementation::Kind::Throw: {
            JSValue thrown = impl->underlyingValue.get();
            if (!setReturnValue(createMockResult(vm, globalObject, "throw"_s, thrown))) {
                return {};
            }
            JSC::throwException(globalObject, scope, thrown);
            return {};
        }
        default: {
            RELEASE_ASSERT_NOT_REACHED();
        }
        }
    }

    if (!setReturnValue(createMockResult(vm, globalObject, "return"_s, instance))) {
        return {};
    }
    return JSValue::encode(instance);
}

void JSMockFunctionPrototype::finishCreation(JSC::VM& vm, JSC::JSGlobalObject* globalObject)
{
    Base::finishCreation(vm);
    reifyStaticProperties(vm, JSMockFunction::info(), JSMockFunctionPrototypeTableValues, *this);
    JSC_TO_STRING_TAG_WITHOUT_TRANSITION();

    this->putDirect(vm, Identifier::fromString(vm, "_isMockFunction"_s), jsBoolean(true), 0);

    // Support `using spy = spyOn(...)` — auto-restores when leaving scope.
    JSValue restoreFn = this->getDirect(vm, Identifier::fromString(vm, "mockRestore"_s));
    this->putDirect(vm, vm.propertyNames->disposeSymbol, restoreFn, static_cast<unsigned>(JSC::PropertyAttribute::Function | JSC::PropertyAttribute::DontEnum));
}

JSC_DEFINE_HOST_FUNCTION(mockImplReturnThisWrapper, (JSC::JSGlobalObject* globalObject, JSC::CallFrame* callframe))
{
    return JSValue::encode(callframe->thisValue().toThis(globalObject, ECMAMode::strict()));
}

JSC_DEFINE_HOST_FUNCTION(mockImplReturnValueWrapper, (JSC::JSGlobalObject*, JSC::CallFrame* callframe))
{
    return JSValue::encode(callframe->thisValue());
}

JSC_DEFINE_HOST_FUNCTION(mockImplRejectedValueWrapper, (JSC::JSGlobalObject* globalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSPromise::rejectedPromise(globalObject, callframe->thisValue())));
}

JSC_DEFINE_HOST_FUNCTION(mockImplThrowWrapper, (JSC::JSGlobalObject* globalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::throwException(globalObject, scope, callframe->thisValue());
    return {};
}

static JSValue getOrCreateMockImplWrapper(JSC::JSGlobalObject* globalObject, JSMockImplementation* impl)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (impl->kind == JSMockImplementation::Kind::Call)
        return impl->underlyingValue.get();

    if (impl->isImplicitUndefined)
        return jsUndefined();

    if (JSValue cached = impl->cachedWrapper.get())
        return cached;

    JSObject* wrapper = nullptr;
    switch (impl->kind) {
    case JSMockImplementation::Kind::ReturnThis:
        wrapper = JSC::JSFunction::create(vm, globalObject, 0, String(), mockImplReturnThisWrapper, ImplementationVisibility::Public);
        break;
    case JSMockImplementation::Kind::ReturnValue: {
        auto* target = JSC::JSFunction::create(vm, globalObject, 0, String(), mockImplReturnValueWrapper, ImplementationVisibility::Public);
        wrapper = JSC::JSBoundFunction::create(vm, globalObject, target, impl->underlyingValue.get(), ArgList(), 0, jsEmptyString(vm), makeSource(""_s, SourceOrigin(), SourceTaintedOrigin::Untainted));
        break;
    }
    case JSMockImplementation::Kind::RejectedValue: {
        auto* target = JSC::JSFunction::create(vm, globalObject, 0, String(), mockImplRejectedValueWrapper, ImplementationVisibility::Public);
        wrapper = JSC::JSBoundFunction::create(vm, globalObject, target, impl->underlyingValue.get(), ArgList(), 0, jsEmptyString(vm), makeSource(""_s, SourceOrigin(), SourceTaintedOrigin::Untainted));
        break;
    }
    case JSMockImplementation::Kind::Throw: {
        auto* target = JSC::JSFunction::create(vm, globalObject, 0, String(), mockImplThrowWrapper, ImplementationVisibility::Public);
        wrapper = JSC::JSBoundFunction::create(vm, globalObject, target, impl->underlyingValue.get(), ArgList(), 0, jsEmptyString(vm), makeSource(""_s, SourceOrigin(), SourceTaintedOrigin::Untainted));
        break;
    }
    case JSMockImplementation::Kind::Call:
        RELEASE_ASSERT_NOT_REACHED();
    }
    RETURN_IF_EXCEPTION(scope, {});

    impl->cachedWrapper.set(vm, impl, wrapper);
    return wrapper;
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionGetMockImplementation, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSMockImplementation* implementation = nullptr;
    if (thisObject->initialImplementation) {
        implementation = tryJSDynamicCast<JSMockImplementation*, Unknown>(thisObject->implementation);
    } else {
        implementation = tryJSDynamicCast<JSMockImplementation*, Unknown>(thisObject->fallbackImplmentation);
        if (!implementation) {
            if (auto* head = tryJSDynamicCast<JSMockImplementation*, Unknown>(thisObject->implementation)) {
                if (!head->isOnce())
                    implementation = head;
            }
        }
    }

    if (implementation) {
        RELEASE_AND_RETURN(scope, JSValue::encode(getOrCreateMockImplWrapper(globalObject, implementation)));
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(jsUndefined()));
}

JSC_DEFINE_CUSTOM_GETTER(jsMockFunctionGetter_mock, (JSC::JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::PropertyName))
{
    Bun::JSMockFunction* thisObject = dynamicDowncast<Bun::JSMockFunction>(JSValue::decode(thisValue));
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    CHECK_IS_MOCK_FUNCTION(JSValue::decode(thisValue))

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject->mock.getInitializedOnMainThread(thisObject)));
}

JSC_DEFINE_CUSTOM_GETTER(jsMockFunctionGetter_protoImpl, (JSC::JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, JSC::PropertyName))
{
    Bun::JSMockFunction* thisObject = dynamicDowncast<Bun::JSMockFunction>(JSValue::decode(thisValue));
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    CHECK_IS_MOCK_FUNCTION(JSValue::decode(thisValue))

    if (auto* impl = tryJSDynamicCast<JSMockImplementation*, Unknown>(thisObject->implementation)) {
        if (impl->kind == JSMockImplementation::Kind::Call) {
            if (impl->underlyingValue) {
                return JSValue::encode(impl->underlyingValue.get());
            }
        }
    }

    return JSValue::encode(jsUndefined());
}

extern "C" [[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue JSMockFunction__getCalls(JSC::JSGlobalObject* globalThis, EncodedJSValue encodedValue)
{
    auto scope = DECLARE_THROW_SCOPE(globalThis->vm());
    JSValue value = JSValue::decode(encodedValue);
    if (auto* mock = tryJSDynamicCast<JSMockFunction*>(value)) {
        RELEASE_AND_RETURN(scope, JSValue::encode(mock->getCalls()));
    }
    return encodedJSUndefined();
}
extern "C" [[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue JSMockFunction__getReturns(JSC::JSGlobalObject* globalThis, EncodedJSValue encodedValue)
{
    auto scope = DECLARE_THROW_SCOPE(globalThis->vm());
    JSValue value = JSValue::decode(encodedValue);
    if (auto* mock = tryJSDynamicCast<JSMockFunction*>(value)) {
        RELEASE_AND_RETURN(scope, JSValue::encode(mock->getReturnValues()));
    }
    return encodedJSUndefined();
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionGetMockName, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue)

    auto* jsName = thisObject->getMockNameString();
    if (!jsName) {
        return JSValue::encode(jsEmptyString(vm));
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(jsName));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockClear, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    thisObject->clear();

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockReset, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    thisObject->reset();

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockRestore, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    thisObject->clearSpy();

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockImplementation, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);

    JSValue thisValue = callframe->thisValue();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue value = callframe->argument(0);

    // This check is for a jest edge case, truthy values will throw but not immediatly, and falsy values return undefined.
    if (value.toBoolean(globalObject)) {
        pushImpl(thisObject, globalObject, JSMockImplementation::Kind::Call, value);
    } else {
        pushImpl(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, jsUndefined(), true);
    }

    return JSValue::encode(thisObject);
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockImplementationOnce, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);

    JSValue thisValue = callframe->thisValue();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue value = callframe->argument(0);

    // This check is for a jest edge case, truthy values will throw but not immediatly, and falsy values return undefined.
    if (value.toBoolean(globalObject)) {
        pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::Call, value);
    } else {
        pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, jsUndefined(), true);
    }

    return JSValue::encode(thisObject);
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockName, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue arg0 = callframe->argument(0);
    if (thisObject->m_flavor == JSMockFunction::MockFlavor::Vitest) {
        if (arg0.isString()) {
            WTF::String name = arg0.toWTFString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            auto* nameStr = name.isEmpty() ? jsString(vm, String("vi.fn()"_s)) : jsString(vm, name);
            thisObject->m_mockName.set(vm, thisObject, nameStr);
        }
        RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
    }

    // https://github.com/jestjs/jest/blob/bd1c6db7c15c23788ca3e09c919138e48dd3b28a/packages/jest-mock/src/index.ts#L849-L856
    if (arg0.toBoolean(globalObject)) {
        WTF::String name = arg0.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        if (thisObject->m_flavor == JSMockFunction::MockFlavor::Bun)
            thisObject->setName(name);
        thisObject->m_mockName.set(vm, thisObject, jsString(vm, name));
    } else {
        RETURN_IF_EXCEPTION(scope, {});
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockReturnThis, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImpl(thisObject, globalObject, JSMockImplementation::Kind::ReturnThis, jsUndefined());

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockReturnValue, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImpl(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockReturnValueOnce, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockResolvedValue, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue resolved = JSC::JSPromise::resolvedPromise(globalObject, callframe->argument(0));
    RETURN_IF_EXCEPTION(scope, {});
    pushImpl(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, resolved);

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockResolvedValueOnce, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue resolved = JSC::JSPromise::resolvedPromise(globalObject, callframe->argument(0));
    RETURN_IF_EXCEPTION(scope, {});
    pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::ReturnValue, resolved);

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockRejectedValue, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImpl(thisObject, globalObject, JSMockImplementation::Kind::RejectedValue, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockRejectedValueOnce, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::RejectedValue, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockThrow, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImpl(thisObject, globalObject, JSMockImplementation::Kind::Throw, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionMockThrowOnce, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    pushImplOnce(thisObject, globalObject, JSMockImplementation::Kind::Throw, callframe->argument(0));

    RELEASE_AND_RETURN(scope, JSValue::encode(thisObject));
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionGetter_mockGetLastCall, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(globalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);
    JSValue thisObject = callframe->thisValue().toThis(globalObject, ECMAMode::strict());
    if (!thisObject.isObject()) [[unlikely]] {
        return JSValue::encode(jsUndefined());
    }
    JSValue callsValue = thisObject.get(globalObject, Identifier::fromString(vm, "calls"_s));
    RETURN_IF_EXCEPTION(throwScope, {});

    if (auto callsArray = dynamicDowncast<JSC::JSArray>(callsValue)) {
        auto len = callsArray->length();
        if (len > 0) {
            return JSValue::encode(callsArray->getIndex(globalObject, len - 1));
        }
    }
    return JSValue::encode(jsUndefined());
}

static JSValue toSettledMockResult(JSC::VM& vm, Zig::GlobalObject* globalObject, JSC::JSValue entry)
{
    auto throwScope = DECLARE_THROW_SCOPE(vm);
    if (!entry.isObject()) {
        return createMockResult(vm, globalObject, "incomplete"_s, jsUndefined());
    }

    JSC::JSObject* obj = entry.getObject();
    JSValue typeValue = obj->get(globalObject, vm.propertyNames->type);
    RETURN_IF_EXCEPTION(throwScope, {});

    if (typeValue.isString()) {
        WTF::String type = typeValue.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(throwScope, {});

        if (type == "throw"_s) {
            JSValue value = obj->get(globalObject, vm.propertyNames->value);
            RETURN_IF_EXCEPTION(throwScope, {});
            return createMockResult(vm, globalObject, "rejected"_s, value);
        }
        if (type == "return"_s) {
            JSValue value = obj->get(globalObject, vm.propertyNames->value);
            RETURN_IF_EXCEPTION(throwScope, {});
            if (auto* promise = dynamicDowncast<JSC::JSPromise>(value)) {
                switch (promise->status()) {
                case JSC::JSPromise::Status::Fulfilled:
                    return createMockResult(vm, globalObject, "fulfilled"_s, promise->result());
                case JSC::JSPromise::Status::Rejected:
                    return createMockResult(vm, globalObject, "rejected"_s, promise->result());
                case JSC::JSPromise::Status::Pending:
                    return createMockResult(vm, globalObject, "incomplete"_s, jsUndefined());
                }
            }
            return createMockResult(vm, globalObject, "fulfilled"_s, value);
        }
    }

    return createMockResult(vm, globalObject, "incomplete"_s, jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionGetter_mockGetSettledResults, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);

    JSValue thisObject = callframe->thisValue().toThis(globalObject, ECMAMode::strict());
    if (!thisObject.isObject()) [[unlikely]] {
        return JSValue::encode(jsUndefined());
    }

    JSValue resultsValue = thisObject.get(globalObject, Identifier::fromString(vm, "results"_s));
    RETURN_IF_EXCEPTION(throwScope, {});

    auto* resultsArray = dynamicDowncast<JSC::JSArray>(resultsValue);
    if (!resultsArray) {
        return JSValue::encode(jsUndefined());
    }

    uint32_t length = resultsArray->length();
    JSC::JSArray* settled = JSC::constructEmptyArray(globalObject, nullptr, 0);
    RETURN_IF_EXCEPTION(throwScope, {});

    if (length == 0) {
        return JSValue::encode(settled);
    }

    if (hasAnyArrayStorage(resultsArray->indexingType())) [[unlikely]] {
        JSC::PropertyNameArrayBuilder keys(vm, JSC::PropertyNameMode::Strings, JSC::PrivateSymbolMode::Exclude);
        resultsArray->methodTable()->getOwnPropertyNames(resultsArray, globalObject, keys, JSC::DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(throwScope, {});
        for (const auto& key : keys) {
            auto index = JSC::parseIndex(key);
            if (!index)
                continue;
            JSValue entry = resultsArray->getIndex(globalObject, *index);
            RETURN_IF_EXCEPTION(throwScope, {});
            JSValue item = toSettledMockResult(vm, globalObject, entry);
            RETURN_IF_EXCEPTION(throwScope, {});
            settled->putDirectIndex(globalObject, *index, item);
            RETURN_IF_EXCEPTION(throwScope, {});
        }
        settled->setLength(globalObject, length);
        RETURN_IF_EXCEPTION(throwScope, {});
        return JSValue::encode(settled);
    }

    for (uint32_t i = 0; i < length; i++) {
        JSValue entry = resultsArray->getIndex(globalObject, i);
        RETURN_IF_EXCEPTION(throwScope, {});
        JSValue item = toSettledMockResult(vm, globalObject, entry);
        RETURN_IF_EXCEPTION(throwScope, {});
        settled->push(globalObject, item);
        RETURN_IF_EXCEPTION(throwScope, {});
    }

    return JSValue::encode(settled);
}

const JSC::ClassInfo MockWithImplementationCleanupData::s_info = { "MockWithImplementationCleanupData"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(MockWithImplementationCleanupData) };

template<typename, JSC::SubspaceAccess mode>
JSC::GCClient::IsoSubspace* MockWithImplementationCleanupData::subspaceFor(JSC::VM& vm)
{
    return WebCore::subspaceForImpl<MockWithImplementationCleanupData, WebCore::UseCustomHeapCellType::No>(
        vm,
        [](auto& spaces) { return spaces.m_clientSubspaceForMockWithImplementationCleanupData.get(); },
        [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForMockWithImplementationCleanupData = std::forward<decltype(space)>(space); },
        [](auto& spaces) { return spaces.m_subspaceForMockWithImplementationCleanupData.get(); },
        [](auto& spaces, auto&& space) { spaces.m_subspaceForMockWithImplementationCleanupData = std::forward<decltype(space)>(space); });
}

MockWithImplementationCleanupData* MockWithImplementationCleanupData::create(VM& vm, Structure* structure)
{
    MockWithImplementationCleanupData* mod = new (NotNull, allocateCell<MockWithImplementationCleanupData>(vm)) MockWithImplementationCleanupData(vm, structure);
    return mod;
}
Structure* MockWithImplementationCleanupData::createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
{
    return Structure::create(vm, globalObject, prototype, TypeInfo(ObjectType, StructureFlags), info());
}

MockWithImplementationCleanupData::MockWithImplementationCleanupData(VM& vm, Structure* structure)
    : Base(vm, structure)
{
}

void MockWithImplementationCleanupData::finishCreation(VM& vm, JSMockFunction* fn, JSValue impl, JSValue tail, JSValue fallback)
{
    Base::finishCreation(vm);
    this->internalField(0).set(vm, this, fn);
    this->internalField(1).set(vm, this, impl);
    this->internalField(2).set(vm, this, tail);
    this->internalField(3).set(vm, this, fallback);
}

template<typename Visitor>
void MockWithImplementationCleanupData::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    auto* thisObject = uncheckedDowncast<MockWithImplementationCleanupData>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitChildren(thisObject, visitor);
}

DEFINE_VISIT_CHILDREN(MockWithImplementationCleanupData);

MockWithImplementationCleanupData* MockWithImplementationCleanupData::create(JSC::JSGlobalObject* globalObject, JSMockFunction* fn, JSValue impl, JSValue tail, JSValue fallback)
{
    auto* obj = create(globalObject->vm(), static_cast<Zig::GlobalObject*>(globalObject)->mockModule.mockWithImplementationCleanupDataStructure.getInitializedOnMainThread(globalObject));
    obj->finishCreation(globalObject->vm(), fn, impl, tail, fallback);
    return obj;
}

JSC_DEFINE_HOST_FUNCTION(jsMockFunctionWithImplementationCleanup, (JSC::JSGlobalObject * jsGlobalObject, JSC::CallFrame* callframe))
{
    auto& vm = jsGlobalObject->vm();
    auto ctx = dynamicDowncast<MockWithImplementationCleanupData>(callframe->argument(1));
    if (!ctx) {
        return JSValue::encode(jsUndefined());
    }

    auto fn = dynamicDowncast<JSMockFunction>(ctx->internalField(0).get());
    fn->implementation.set(vm, fn, ctx->internalField(1).get());
    fn->tail.set(vm, fn, ctx->internalField(2).get());
    fn->fallbackImplmentation.set(vm, fn, ctx->internalField(3).get());
    syncMockPrototypeForCurrentImpl(fn, uncheckedDowncast<Zig::GlobalObject>(jsGlobalObject), vm);

    return JSValue::encode(jsUndefined());
}
JSC_DEFINE_HOST_FUNCTION(jsMockFunctionWithImplementation, (JSC::JSGlobalObject * jsGlobalObject, JSC::CallFrame* callframe))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(jsGlobalObject);

    JSValue thisValue = callframe->thisValue();
    JSMockFunction* thisObject = dynamicDowncast<JSMockFunction>(thisValue);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    CHECK_IS_MOCK_FUNCTION(thisValue);

    JSValue tempImplValue = callframe->argument(0);
    JSValue callback = callframe->argument(1);
    JSC::CallData callData = JSC::getCallData(callback);
    if (callData.type == JSC::CallData::Type::None) [[unlikely]] {
        throwTypeError(globalObject, scope, "Expected mock implementation to be callable"_s);
        return {};
    }

    auto lastImpl = thisObject->implementation.get();
    auto lastTail = thisObject->tail.get();
    auto lastFallback = thisObject->fallbackImplmentation.get();

    JSMockImplementation* impl = JSMockImplementation::create(
        globalObject,
        globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject),
        JSMockImplementation::Kind::Call,
        tempImplValue,
        false);

    thisObject->implementation.set(vm, thisObject, impl);
    thisObject->fallbackImplmentation.clear();
    thisObject->tail.clear();
    syncMockPrototype(thisObject, globalObject, vm, JSMockImplementation::Kind::Call, tempImplValue);

    MarkedArgumentBuffer args;
    NakedPtr<JSC::Exception> exception;
    JSValue returnValue = JSC::call(globalObject, callback, callData, jsUndefined(), args, exception);

    if (auto promise = tryJSDynamicCast<JSC::JSPromise*>(returnValue)) {
        auto capability = JSC::JSPromise::createNewPromiseCapability(globalObject, globalObject->promiseConstructor());
        auto ctx = MockWithImplementationCleanupData::create(globalObject, thisObject, lastImpl, lastTail, lastFallback);

        JSFunction* cleanup = globalObject->mockModule.withImplementationCleanupFunction.getInitializedOnMainThread(globalObject);
        JSFunction* performPromiseThenFunction = globalObject->performPromiseThenFunction();
        auto callData = JSC::getCallData(performPromiseThenFunction);
        MarkedArgumentBuffer arguments;
        arguments.append(promise);
        arguments.append(cleanup);
        arguments.append(cleanup);
        arguments.append(capability);
        arguments.append(ctx);
        ASSERT(!arguments.hasOverflowed());
        call(globalObject, performPromiseThenFunction, callData, jsUndefined(), arguments);
        RETURN_IF_EXCEPTION(scope, {});

        return JSC::JSValue::encode(promise);
    }

    thisObject->implementation.set(vm, thisObject, lastImpl);
    thisObject->tail.set(vm, thisObject, lastTail);
    thisObject->fallbackImplmentation.set(vm, thisObject, lastFallback);
    syncMockPrototypeForCurrentImpl(thisObject, globalObject, vm);

    if (exception) [[unlikely]] {
        throwException(globalObject, scope, exception);
        return {};
    }

    return JSC::JSValue::encode(jsUndefined());
}
} // namespace Bun

using namespace Bun;
using namespace JSC;

BUN_DEFINE_HOST_FUNCTION(JSMock__jsUseRealTimers, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    globalObject->overridenDateNow = PNaN;
    return JSValue::encode(callframe->thisValue());
}

// Helper function for Zig to set the overriden Date.now() time
extern "C" [[ZIG_EXPORT(nothrow)]] void JSMock__setOverridenDateNow(JSC::JSGlobalObject* globalObject, double time_ms)
{
    globalObject->overridenDateNow = time_ms;
}

// Helper function for Zig to get the current Unix epoch time in milliseconds
extern "C" [[ZIG_EXPORT(nothrow)]] double JSMock__getCurrentUnixTimeMs()
{
    return WTF::WallTime::now().secondsSinceEpoch().milliseconds();
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsNow, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    return JSValue::encode(jsNumber(globalObject->jsDateNow()));
}
BUN_DEFINE_HOST_FUNCTION(JSMock__jsSetSystemTime, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSValue argument0 = callframe->argument(0);

    if (auto* dateInstance = dynamicDowncast<DateInstance>(argument0)) {
        if (std::isfinite(dateInstance->internalNumber())) {
            globalObject->overridenDateNow = dateInstance->internalNumber();
        }
        return JSValue::encode(callframe->thisValue());
    }
    // finite number (including 0 and pre-epoch negative timestamps) is a valid date; otherwise reset to real clock (PNaN)
    globalObject->overridenDateNow = (argument0.isNumber() && std::isfinite(argument0.asNumber())) ? argument0.asNumber() : PNaN;

    return JSValue::encode(callframe->thisValue());
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsRestoreAllMocks, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSMock__resetSpies(uncheckedDowncast<Zig::GlobalObject>(globalObject));
    return JSValue::encode(callframe->thisValue());
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsClearAllMocks, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callframe))
{
    JSMock__clearAllMocks(uncheckedDowncast<Zig::GlobalObject>(globalObject));
    return JSValue::encode(callframe->thisValue());
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsResetAllMocks, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    if (!globalObject->mockModule.activeMocks) {
        return JSValue::encode(callframe->thisValue());
    }
    auto spiesValue = globalObject->mockModule.activeMocks.get();
    ActiveSpySet* activeSpies = uncheckedDowncast<ActiveSpySet>(spiesValue);
    MarkedArgumentBuffer active;
    activeSpies->takeSnapshot(active);
    size_t size = active.size();

    for (size_t i = 0; i < size; ++i) {
        JSValue spy = active.at(i);
        if (!spy.isObject())
            continue;
        auto* spyObject = uncheckedDowncast<JSMockFunction>(spy);
        spyObject->reset();
    }
    return JSValue::encode(callframe->thisValue());
}

static WTF::String formatSpyPropertyName(const JSC::PropertyName& propertyKey, const WTF::String& prefix = emptyString())
{
    WTF::String base;
    if (propertyKey.isSymbol()) {
        auto* uid = propertyKey.uid();
        WTF::String desc = uid ? String(uid) : emptyString();
        base = !desc.isEmpty() ? WTF::makeString('[', desc, ']') : emptyString();
    } else {
        base = String(propertyKey.publicName());
    }
    if (prefix.isEmpty() || base.isEmpty())
        return base;
    return WTF::makeString(prefix, base);
}

static EncodedJSValue createSpyOn(JSC::JSGlobalObject* lexicalGlobalObject, JSC::CallFrame* callframe, JSMockFunction::MockFlavor flavor)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* globalObject = dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    if (!globalObject) [[unlikely]] {
        throwVMError(globalObject, scope, "Cannot run spyOn from a different global context"_s);
        return {};
    }

    JSValue objectValue = callframe->argument(0);
    JSValue propertyKeyValue = callframe->argument(1);

    if (callframe->argumentCount() < 2 || !objectValue.isObject()) {
        throwVMError(globalObject, scope, "spyOn(target, prop) expects a target object and a property key"_s);
        return {};
    }

    PropertyName propertyKey = propertyKeyValue.toPropertyKey(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    if (propertyKey.isNull()) {
        throwVMError(globalObject, scope, "spyOn(target, prop) expects a property key"_s);
        return {};
    }

    JSC::JSObject* object = objectValue.getObject();
    if (object->type() == JSC::JSType::GlobalProxyType)
        object = uncheckedDowncast<JSC::JSGlobalProxy>(object)->target();
    JSC::JSObject* installTarget = object;
    if (auto* vmGlobal = dynamicDowncast<Bun::NodeVMGlobalObject>(object)) {
        if (auto* sandbox = vmGlobal->isNotContextified() ? static_cast<JSC::JSObject*>(vmGlobal->specialSandbox()) : vmGlobal->contextifiedObject()) {
            bool sandboxHas = sandbox->hasProperty(globalObject, propertyKey);
            RETURN_IF_EXCEPTION(scope, {});
            if (sandboxHas)
                installTarget = sandbox;
        }
    }
    if (object->type() == JSC::WebAssemblyGCObjectType) {
        throwVMTypeError(globalObject, scope, "spyOn(target, prop) does not support WebAssembly GC objects"_s);
        return {};
    }

    JSC::PropertySlot slot(object, JSC::PropertySlot::InternalMethodType::HasProperty);
    bool hasValue = object->getPropertySlot(globalObject, propertyKey, slot);
    RETURN_IF_EXCEPTION(scope, {});

    JSValue accessTypeValue = callframe->argument(2);
    bool hasAccessType = !accessTypeValue.isUndefined();
    bool isGetter = true;
    if (hasAccessType) {
        if (!accessTypeValue.isString()) {
            throwVMTypeError(globalObject, scope, "spyOn(target, prop, accessType) expects accessType to be \"get\" or \"set\""_s);
            return {};
        }
        WTF::String accessType = accessTypeValue.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        if (accessType == "get"_s) {
            isGetter = true;
        } else if (accessType == "set"_s) {
            isGetter = false;
        } else {
            throwVMTypeError(globalObject, scope, "spyOn(target, prop, accessType) expects accessType to be \"get\" or \"set\""_s);
            return {};
        }

        if (tryJSDynamicCast<JSModuleNamespaceObject*>(object)) {
            throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the "_s, isGetter ? "getter"_s : "setter"_s, " of the `"_s, propertyKey.publicName(), "` export because the exports of a module namespace object are not accessors"_s));
            return {};
        }

        if (!hasValue) {
            throwVMTypeError(globalObject, scope, WTF::makeString("spyOn(target, prop, accessType) expects target to have the property `"_s, propertyKey.isSymbol() ? WTF::makeString("Symbol("_s, String(propertyKey.uid()), ")"_s) : String(propertyKey.publicName()), "`"_s));
            return {};
        }

        if (propertyKey == vm.propertyNames->prototype && object->inherits<JSC::JSFunction>()) {
            throwVMError(globalObject, scope, "Cannot spy on the `prototype` property because it is not a function"_s);
            return {};
        }

        JSC::PropertySlot ownSlot(installTarget, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
        bool hasOwn = installTarget->getOwnPropertySlot(installTarget, globalObject, propertyKey, ownSlot);
        RETURN_IF_EXCEPTION(scope, {});
        bool isMockFunctionPrototype = (propertyKey == vm.propertyNames->prototype) && installTarget->inherits<JSMockFunction>();
        if (hasOwn && !isMockFunctionPrototype && (ownSlot.attributes() & PropertyAttribute::DontDelete)) {
            throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the "_s, isGetter ? "getter"_s : "setter"_s, " of the `"_s, propertyKey.publicName(), "` property because it cannot be redefined"_s));
            return {};
        }
    }

    if (!hasValue && !hasAccessType) {
        if (tryJSDynamicCast<JSModuleNamespaceObject*>(object)) {
            throwVMTypeError(globalObject, scope, WTF::makeString("spyOn(target, prop) expects the module namespace object to export `"_s, propertyKey.publicName(), "`"_s));
            return {};
        }
    }

    // easymode: regular property, custom property (e.g. Bun.sql), or missing property
    if (!hasAccessType && (!hasValue || slot.isValue() || slot.isCustom())) {
        JSValue value = jsUndefined();
        bool hasOwnRegular = false;
        if (hasValue) {
            if (slot.isTaintedByOpaqueObject()) [[unlikely]] {
                // if it's a Proxy or JSModuleNamespaceObject
                value = object->get(globalObject, propertyKey);
                RETURN_IF_EXCEPTION(scope, {});
            } else {
                value = slot.getValue(globalObject, propertyKey);
                RETURN_IF_EXCEPTION(scope, {});
            }

            if (dynamicDowncast<JSMockFunction>(value)) {
                return JSValue::encode(value);
            }

            if (shouldUseDefineOwnProperty(installTarget)) {
                JSC::PropertyDescriptor ownDesc;
                hasOwnRegular = installTarget->getOwnPropertyDescriptor(globalObject, propertyKey, ownDesc);
            } else {
                JSC::PropertySlot ownSlot(installTarget, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
                hasOwnRegular = (installTarget == object && (object->isGlobalObject() || object->type() == JSC::GlobalProxyType))
                    || installTarget->getOwnPropertySlot(installTarget, globalObject, propertyKey, ownSlot);
            }
            RETURN_IF_EXCEPTION(scope, {});
        }

        auto* mock = JSMockFunction::create(vm, globalObject, globalObject->mockModule.mockFunctionStructure.getInitializedOnMainThread(globalObject), CallbackKind::GetterSetter);
        mock->spyTarget = JSC::Weak<JSObject>(installTarget, &weakValueHandleOwner(), nullptr);
        mock->spyIdentifier = propertyKey.isSymbol() ? Identifier::fromUid(vm, propertyKey.uid()) : Identifier::fromString(vm, propertyKey.publicName());
        mock->spyAttributes = hasValue ? slot.attributes() : 0;
        if (!hasOwnRegular) {
            mock->spyAttributes |= JSMockFunction::SpyAttributeInherited;
        }
        unsigned attributes = 0;

        if (hasValue && ((slot.attributes() & PropertyAttribute::Function) != 0 || (value.isCell() && value.isCallable()))) {
            if (hasValue)
                attributes = slot.attributes() & ~PropertyAttribute::CustomAccessorOrValue;

            mock->copyNameAndLength(vm, globalObject, value);
            RETURN_IF_EXCEPTION(scope, {});
            if (propertyKey.isSymbol()) {
                mock->setName(formatSpyPropertyName(propertyKey));
            }
            mock->initFlavorMockName(vm, flavor, true);

            if (JSModuleNamespaceObject* moduleNamespaceObject = tryJSDynamicCast<JSModuleNamespaceObject*>(object)) {
                moduleNamespaceObject->overrideExportValue(globalObject, propertyKey, mock);
                mock->spyAttributes |= JSMockFunction::SpyAttributeESModuleNamespace;
            } else {
                setSpyDataProperty(vm, globalObject, installTarget, propertyKey, mock, attributes, true);
            }

            RETURN_IF_EXCEPTION(scope, {});

            pushImpl(mock, globalObject, JSMockImplementation::Kind::Call, value);
            if (flavor == JSMockFunction::MockFlavor::Vitest) {
                JSMockImplementation* initial = JSMockImplementation::create(globalObject, globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject), JSMockImplementation::Kind::Call, value, false);
                mock->initialImplementation.set(vm, mock, initial);
            }
        } else {
            // JSFunction::getOwnPropertySlot serves `prototype` straight from property storage, ignoring
            // the Accessor attribute, so a GetterSetter installed here would escape to script as a raw cell.
            if (propertyKey == vm.propertyNames->prototype && object->inherits<JSC::JSFunction>()) {
                throwVMError(globalObject, scope, "Cannot spy on the `prototype` property because it is not a function"_s);
                return {};
            }

            if (hasValue)
                attributes = slot.attributes() & ~PropertyAttribute::CustomAccessorOrValue;

            attributes |= PropertyAttribute::Accessor;

            if (JSModuleNamespaceObject* moduleNamespaceObject = tryJSDynamicCast<JSModuleNamespaceObject*>(object)) {
                moduleNamespaceObject->overrideExportValue(globalObject, propertyKey, mock);
                mock->spyAttributes |= JSMockFunction::SpyAttributeESModuleNamespace;
            } else {
                setSpyAccessorProperty(vm, globalObject, installTarget, propertyKey, (!hasAccessType || isGetter) ? mock : nullptr, (!hasAccessType || !isGetter) ? mock : nullptr, attributes, true);
            }

            // mock->setName(propertyKey.publicName());
            mock->initFlavorMockName(vm, flavor, true);
            RETURN_IF_EXCEPTION(scope, {});

            pushImpl(mock, globalObject, JSMockImplementation::Kind::ReturnValue, value);
            if (flavor == JSMockFunction::MockFlavor::Vitest) {
                JSMockImplementation* initial = JSMockImplementation::create(globalObject, globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject), JSMockImplementation::Kind::ReturnValue, value, false);
                mock->initialImplementation.set(vm, mock, initial);
            }
        }

        mock->spyOriginal.set(vm, mock, value);

        {
            if (!globalObject->mockModule.activeSpies) {
                ActiveSpySet* activeSpies = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
                globalObject->mockModule.activeSpies.set(vm, globalObject, activeSpies);
            }
            ActiveSpySet* activeSpies = uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeSpies.get());
            activeSpies->add(vm, mock, mock);
        }

        {
            if (!globalObject->mockModule.activeMocks) {
                ActiveSpySet* activeMocks = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
                globalObject->mockModule.activeMocks.set(vm, globalObject, activeMocks);
            }
            ActiveSpySet* activeMocks = uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeMocks.get());
            activeMocks->add(vm, mock, mock);
        }

        return JSValue::encode(mock);
    }

    // accessor property (getter/setter)
    if (slot.isAccessor()) {
        JSC::PropertySlot ownSlot(installTarget, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
        bool hasOwn = installTarget->getOwnPropertySlot(installTarget, globalObject, propertyKey, ownSlot);
        RETURN_IF_EXCEPTION(scope, {});

        JSC::GetterSetter* originalGS = slot.getterSetter();
        JSObject* origGetter = originalGS ? originalGS->getter() : nullptr;
        JSObject* origSetter = originalGS ? originalGS->setter() : nullptr;
        JSValue targetValue;
        if (!hasAccessType) {
            if (slot.isTaintedByOpaqueObject()) [[unlikely]] {
                targetValue = object->get(globalObject, propertyKey);
                RETURN_IF_EXCEPTION(scope, {});
            } else if (origGetter) {
                JSC::CallData callData = JSC::getCallData(origGetter);
                targetValue = JSC::call(globalObject, origGetter, callData, object, ArgList());
                RETURN_IF_EXCEPTION(scope, {});
            } else {
                targetValue = jsUndefined();
            }

            if (dynamicDowncast<JSMockFunction>(targetValue)) {
                return JSValue::encode(targetValue);
            }

            if (!targetValue.isCell() || !targetValue.isCallable()) {
                ASCIILiteral typeName = targetValue.isUndefined() ? "undefined"_s
                    : targetValue.isNull() ? "null"_s
                    : targetValue.isNumber() ? "number"_s
                    : targetValue.isBoolean() ? "boolean"_s
                    : targetValue.isString() ? "string"_s
                    : targetValue.isSymbol() ? "symbol"_s
                    : targetValue.isBigInt() ? "bigint"_s
                    : "object"_s;
                throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the `"_s, propertyKey.publicName(), "` property because it is not a function; "_s, typeName, " given instead"_s));
                return {};
            }
        } else {
            JSObject* targetFn = isGetter ? origGetter : origSetter;
            if (!targetFn) {
                throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the "_s, isGetter ? "getter"_s : "setter"_s, " of the `"_s, propertyKey.publicName(), "` property because it does not exist"_s));
                return {};
            }

            if (dynamicDowncast<JSMockFunction>(targetFn)) {
                return JSValue::encode(targetFn);
            }
            targetValue = targetFn;
        }

        bool isMockFunctionPrototype = (propertyKey == vm.propertyNames->prototype) && installTarget->inherits<JSMockFunction>();
        if (hasOwn && !isMockFunctionPrototype && (ownSlot.attributes() & PropertyAttribute::DontDelete)) {
            if (!hasAccessType)
                throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the `"_s, propertyKey.publicName(), "` property because it cannot be redefined"_s));
            else
                throwVMTypeError(globalObject, scope, WTF::makeString("Cannot spy on the "_s, isGetter ? "getter"_s : "setter"_s, " of the `"_s, propertyKey.publicName(), "` property because it cannot be redefined"_s));
            return {};
        }

        auto* mock = JSMockFunction::create(vm, globalObject, globalObject->mockModule.mockFunctionStructure.getInitializedOnMainThread(globalObject), CallbackKind::GetterSetter);
        mock->spyTarget = JSC::Weak<JSObject>(installTarget, &weakValueHandleOwner(), nullptr);
        mock->spyIdentifier = propertyKey.isSymbol() ? Identifier::fromUid(vm, propertyKey.uid()) : Identifier::fromString(vm, propertyKey.publicName());
        unsigned baseAttrs = slot.attributes() & ~PropertyAttribute::CustomAccessorOrValue;
        mock->spyAttributes = baseAttrs | ((!hasAccessType || isGetter) ? JSMockFunction::SpyAttributeAccessorGetter : JSMockFunction::SpyAttributeAccessorSetter) | (hasOwn ? 0 : JSMockFunction::SpyAttributeInherited);
        if (originalGS) {
            mock->spyOriginal.set(vm, mock, originalGS);
        }

        mock->copyNameAndLength(vm, globalObject, targetValue);
        RETURN_IF_EXCEPTION(scope, {});
        if (!hasAccessType) {
            if (propertyKey.isSymbol()) {
                mock->setName(formatSpyPropertyName(propertyKey));
            }
        } else if (!mock->jsName() || mock->jsName()->length() == 0 || propertyKey.isSymbol()) {
            mock->setName(formatSpyPropertyName(propertyKey, isGetter ? "get "_s : "set "_s));
        }
        mock->initFlavorMockName(vm, flavor, true);

        JSObject* newGetter = origGetter;
        JSObject* newSetter = origSetter;
        if (!hasAccessType) {
            auto* getterTarget = JSC::JSFunction::create(vm, globalObject, 0, String(), mockImplReturnValueWrapper, ImplementationVisibility::Public);
            newGetter = JSC::JSBoundFunction::create(vm, globalObject, getterTarget, mock, ArgList(), 0, jsEmptyString(vm), makeSource(""_s, SourceOrigin(), SourceTaintedOrigin::Untainted));
            RETURN_IF_EXCEPTION(scope, {});
        } else if (isGetter) {
            newGetter = static_cast<JSObject*>(mock);
        } else {
            newSetter = static_cast<JSObject*>(mock);
        }
        setSpyAccessorProperty(vm, globalObject, installTarget, propertyKey, newGetter, newSetter, baseAttrs, true);
        RETURN_IF_EXCEPTION(scope, {});

        pushImpl(mock, globalObject, JSMockImplementation::Kind::Call, targetValue);
        if (flavor == JSMockFunction::MockFlavor::Vitest) {
            JSMockImplementation* initial = JSMockImplementation::create(globalObject, globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject), JSMockImplementation::Kind::Call, targetValue, false);
            mock->initialImplementation.set(vm, mock, initial);
        }

        {
            if (!globalObject->mockModule.activeSpies) {
                ActiveSpySet* activeSpies = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
                globalObject->mockModule.activeSpies.set(vm, globalObject, activeSpies);
            }
            ActiveSpySet* activeSpies = uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeSpies.get());
            activeSpies->add(vm, mock, mock);
        }
        {
            if (!globalObject->mockModule.activeMocks) {
                ActiveSpySet* activeMocks = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
                globalObject->mockModule.activeMocks.set(vm, globalObject, activeMocks);
            }
            ActiveSpySet* activeMocks = uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeMocks.get());
            activeMocks->add(vm, mock, mock);
        }

        return JSValue::encode(mock);
    }

    throwVMError(globalObject, scope, "spyOn(target, prop) does not support accessor properties yet"_s);
    return {};
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsSpyOn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createSpyOn(lexicalGlobalObject, callframe, JSMockFunction::MockFlavor::Bun);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsJestSpyOn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createSpyOn(lexicalGlobalObject, callframe, JSMockFunction::MockFlavor::Jest);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsViSpyOn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createSpyOn(lexicalGlobalObject, callframe, JSMockFunction::MockFlavor::Vitest);
}

static EncodedJSValue createMockFn(JSC::JSGlobalObject* lexicalGlobalObject, JSC::CallFrame* callframe, bool saveInitial, JSMockFunction::MockFlavor flavor)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSMockFunction* thisObject = JSMockFunction::create(
        vm,
        globalObject,
        globalObject->mockModule.mockFunctionStructure.getInitializedOnMainThread(globalObject));

    if (!thisObject) [[unlikely]] {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    if (callframe->argumentCount() > 0) {
        JSValue value = callframe->argument(0);
        JSMockImplementation::Kind kind = value.isCallable()
            ? JSMockImplementation::Kind::Call
            : JSMockImplementation::Kind::ReturnValue;
        if (value.isCallable()) {
            thisObject->copyNameAndLength(vm, lexicalGlobalObject, value);
            RETURN_IF_EXCEPTION(scope, {});
            if (flavor == JSMockFunction::MockFlavor::Vitest)
                thisObject->setName("Mock"_s);
        } else {
            thisObject->setName(flavor == JSMockFunction::MockFlavor::Vitest ? "Mock"_s : "mockConstructor"_s);
        }
        pushImpl(thisObject, globalObject, kind, value, !value.isCallable());
        if (saveInitial) {
            JSMockImplementation* initial = JSMockImplementation::create(
                globalObject,
                globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject),
                kind,
                value,
                false);
            thisObject->initialImplementation.set(vm, thisObject, initial);
        }
    } else {
        thisObject->setName(flavor == JSMockFunction::MockFlavor::Vitest ? "Mock"_s : "mockConstructor"_s);
    }
    thisObject->initFlavorMockName(vm, flavor, false);

    if (!globalObject->mockModule.activeMocks) {
        ActiveSpySet* activeMocks = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
        globalObject->mockModule.activeMocks.set(vm, globalObject, activeMocks);
    }

    ActiveSpySet* activeMocks = uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeMocks.get());
    activeMocks->add(vm, thisObject, thisObject);

    return JSValue::encode(thisObject);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsMockFn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createMockFn(lexicalGlobalObject, callframe, false, JSMockFunction::MockFlavor::Bun);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsJestFn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createMockFn(lexicalGlobalObject, callframe, false, JSMockFunction::MockFlavor::Jest);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsViFn, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    return createMockFn(lexicalGlobalObject, callframe, true, JSMockFunction::MockFlavor::Vitest);
}

BUN_DEFINE_HOST_FUNCTION(JSMock__jsIsMockFunction, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    if (callframe->argumentCount() < 1) {
        return JSValue::encode(jsBoolean(false));
    }
    JSValue val = callframe->argument(0);
    return JSValue::encode(jsBoolean(dynamicDowncast<JSMockFunction>(val) != nullptr));
}

static bool shouldKeepAsIs(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSObject* obj)
{
    if (obj == globalObject)
        return true;
    if (dynamicDowncast<JSMockFunction>(obj))
        return true;
    if (tryJSDynamicCast<JSModuleNamespaceObject*>(obj))
        return false;
    if (obj->isCallable() || JSC::isArray(globalObject, obj))
        return false;

    switch (obj->type()) {
    case JSC::JSDateType:
    case JSC::RegExpObjectType:
    case JSC::JSMapType:
    case JSC::JSSetType:
    case JSC::JSWeakMapType:
    case JSC::JSWeakSetType:
    case JSC::JSPromiseType:
    case JSC::ErrorInstanceType:
    case JSC::ArrayBufferType:
    case JSC::ProxyObjectType:
    case JSC::NumberObjectType:
    case JSC::StringObjectType:
    case JSC::BooleanObjectType:
        return true;
    default:
        break;
    }
    if (JSC::isTypedView(obj->type()))
        return true;

    JSC::PropertySlot slot(obj, JSC::PropertySlot::InternalMethodType::GetOwnProperty);
    if (obj->getPropertySlot(globalObject, vm.propertyNames->toStringTagSymbol, slot) && slot.isValue()) {
        JSC::JSValue tag = slot.getValue(globalObject, vm.propertyNames->toStringTagSymbol);
        if (tag.isString()) {
            WTF::String str = tag.toWTFString(globalObject);
            if (str != "Object"_s && str != "Module"_s)
                return true;
        }
    }
    return false;
}

static JSMockFunction* createMockObjectFunction(JSC::VM& vm, Zig::GlobalObject* globalObject, JSC::JSObject* src, bool spy)
{
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSMockFunction* mockFn = JSMockFunction::create(
        vm,
        globalObject,
        globalObject->mockModule.mockFunctionStructure.getInitializedOnMainThread(globalObject));
    if (!mockFn) [[unlikely]] {
        throwOutOfMemoryError(globalObject, scope);
        return nullptr;
    }
    mockFn->copyNameAndLength(vm, globalObject, src);
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (spy) {
        pushImpl(mockFn, globalObject, JSMockImplementation::Kind::Call, src, false);
        JSMockImplementation* initial = JSMockImplementation::create(
            globalObject,
            globalObject->mockModule.mockImplementationStructure.getInitializedOnMainThread(globalObject),
            JSMockImplementation::Kind::Call,
            src,
            false);
        mockFn->initialImplementation.set(vm, mockFn, initial);
    }
    mockFn->initFlavorMockName(vm, JSMockFunction::MockFlavor::Vitest, spy);

    if (!globalObject->mockModule.activeMocks) {
        ActiveSpySet* activeMocks = ActiveSpySet::create(vm, globalObject->mockModule.activeSpySetStructure.getInitializedOnMainThread(globalObject));
        globalObject->mockModule.activeMocks.set(vm, globalObject, activeMocks);
    }
    uncheckedDowncast<ActiveSpySet>(globalObject->mockModule.activeMocks.get())->add(vm, mockFn, mockFn);
    return mockFn;
}

namespace Bun {
JSC::JSValue mockObject(Zig::GlobalObject* globalObject, JSC::JSValue rootVal, bool spy, bool leaveOriginalAlone)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    (void)leaveOriginalAlone;

    if (!rootVal.isObject())
        return rootVal;

    JSObject* rootObj = rootVal.getObject();
    if (shouldKeepAsIs(vm, globalObject, rootObj))
        return rootVal;
    RETURN_IF_EXCEPTION(scope, {});

    JSMap* seen = JSMap::create(vm, globalObject->mapStructure());
    MarkedArgumentBuffer seenRoot;
    seenRoot.append(seen);
    MarkedArgumentBuffer srcWorklist;
    MarkedArgumentBuffer dstWorklist;

    auto allocateTarget = [&](JSObject* src, bool& outNeedsWalk) -> JSObject* {
        outNeedsWalk = false;
        JSValue existing = seen->get(globalObject, src);
        if (!existing.isUndefined())
            return existing.getObject();

        JSObject* dst = nullptr;
        bool isNamespace = tryJSDynamicCast<JSModuleNamespaceObject*>(src) != nullptr;
        bool isArr = !isNamespace && JSC::isArray(globalObject, src);
        if (scope.exception())
            return nullptr;

        if (isArr) {
            JSArray* dstArr = JSArray::tryCreate(vm, globalObject->arrayStructureForIndexingTypeDuringAllocation(ArrayWithUndecided), 0);
            if (!dstArr) [[unlikely]] {
                throwOutOfMemoryError(globalObject, scope);
                return nullptr;
            }
            if (spy) {
                JSValue lenVal = src->get(globalObject, vm.propertyNames->length);
                RETURN_IF_EXCEPTION(scope, nullptr);
                uint32_t len = lenVal.toUInt32(globalObject);
                RETURN_IF_EXCEPTION(scope, nullptr);
                dstArr->setLength(globalObject, len);
                RETURN_IF_EXCEPTION(scope, nullptr);
                outNeedsWalk = true;
            }
            dst = dstArr;
        } else if (src->isCallable()) {
            dst = createMockObjectFunction(vm, globalObject, src, spy);
            RETURN_IF_EXCEPTION(scope, nullptr);
            outNeedsWalk = true;
        } else if (isNamespace) {
            dst = JSC::constructEmptyObject(vm, globalObject->nullPrototypeObjectStructure());
            dst->putDirect(vm, vm.propertyNames->toStringTagSymbol, jsString(vm, String("Module"_s)), static_cast<unsigned>(PropertyAttribute::DontEnum));
            outNeedsWalk = true;
        } else if (spy) {
            dst = src;
            outNeedsWalk = true;
        } else {
            dst = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype());
            outNeedsWalk = true;
        }

        seen->set(globalObject, src, dst);
        if (outNeedsWalk) {
            srcWorklist.append(src);
            dstWorklist.append(dst);
        }
        return dst;
    };

    bool unused = false;
    JSObject* result = allocateTarget(rootObj, unused);
    RETURN_IF_EXCEPTION(scope, {});

    for (size_t i = 0; i < srcWorklist.size(); ++i) {
        JSObject* src = srcWorklist.at(i).getObject();
        JSObject* dst = dstWorklist.at(i).getObject();
        bool dstIsArray = JSC::isArray(globalObject, dst);
        bool dstInPlace = (src == dst);
        bool dstIsExtensible = !dstInPlace || dst->isExtensible(globalObject);
        RETURN_IF_EXCEPTION(scope, {});

        PropertyNameArrayBuilder keys(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
        src->methodTable()->getOwnPropertyNames(src, globalObject, keys, DontEnumPropertiesMode::Include);
        RETURN_IF_EXCEPTION(scope, {});

        for (const Identifier& key : keys) {
            if (dstIsArray && key == vm.propertyNames->length)
                continue;
            if (src->isCallable() && (key == vm.propertyNames->name || key == vm.propertyNames->length || key == vm.propertyNames->arguments || key == vm.propertyNames->caller))
                continue;
            if (key == vm.propertyNames->toStringTagSymbol && tryJSDynamicCast<JSModuleNamespaceObject*>(src))
                continue;

            PropertyDescriptor desc;
            bool hasOwn = src->getOwnPropertyDescriptor(globalObject, key, desc);
            RETURN_IF_EXCEPTION(scope, {});
            if (!hasOwn)
                continue;

            if (desc.isAccessorDescriptor()) {
                if (!dstInPlace) {
                    PropertyDescriptor mockDesc;
                    mockDesc.setEnumerable(desc.enumerable());
                    mockDesc.setConfigurable(desc.configurable());
                    if (desc.getter().isCallable()) {
                        auto* g = createMockObjectFunction(vm, globalObject, desc.getter().getObject(), false);
                        RETURN_IF_EXCEPTION(scope, {});
                        mockDesc.setGetter(g);
                    }
                    if (desc.setter().isCallable()) {
                        auto* s = createMockObjectFunction(vm, globalObject, desc.setter().getObject(), false);
                        RETURN_IF_EXCEPTION(scope, {});
                        mockDesc.setSetter(s);
                    }
                    dst->methodTable()->defineOwnProperty(dst, globalObject, key, mockDesc, false);
                    RETURN_IF_EXCEPTION(scope, {});
                }
                continue;
            }

            if (dstInPlace && (!desc.writable() || !dstIsExtensible))
                continue;

            JSValue val = desc.value();
            JSValue mapped = val;
            if (val.isObject()) {
                JSObject* valObj = val.getObject();
                if (!shouldKeepAsIs(vm, globalObject, valObj)) {
                    RETURN_IF_EXCEPTION(scope, {});
                    bool childWalk = false;
                    mapped = allocateTarget(valObj, childWalk);
                    RETURN_IF_EXCEPTION(scope, {});
                }
                RETURN_IF_EXCEPTION(scope, {});
            }

            if (mapped == val && dstInPlace)
                continue;

            if (auto index = parseIndex(key)) {
                dst->putDirectIndex(globalObject, *index, mapped, 0, PutDirectIndexLikePutDirect);
                RETURN_IF_EXCEPTION(scope, {});
            } else {
                dst->putDirect(vm, key, mapped, 0);
            }
        }
    }

    return result;
}
} // namespace Bun

BUN_DEFINE_HOST_FUNCTION(JSMock__jsMockObject, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callframe))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (callframe->argumentCount() < 1)
        return JSValue::encode(jsUndefined());

    JSValue rootVal = callframe->argument(0);
    bool spy = false;
    if (callframe->argumentCount() > 1 && callframe->argument(1).isObject()) {
        JSValue spyOpt = callframe->argument(1).get(globalObject, Identifier::fromString(vm, "spy"_s));
        RETURN_IF_EXCEPTION(scope, {});
        spy = spyOpt.toBoolean(globalObject);
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(Bun::mockObject(globalObject, rootVal, spy, false)));
}

#undef CHECK_IS_MOCK_FUNCTION
