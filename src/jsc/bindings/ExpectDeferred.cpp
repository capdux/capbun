#include "root.h"

#include "ErrorStackTrace.h"
#include "ZigGlobalObject.h"
#include "headers-handwritten.h"
#include <JavaScriptCore/ErrorInstance.h>
#include <JavaScriptCore/Exception.h>
#include <JavaScriptCore/JSBoundFunction.h>
#include <JavaScriptCore/JSDestructibleObject.h>
#include <JavaScriptCore/JSFunction.h>
#include <JavaScriptCore/JSPromise.h>
#include <JavaScriptCore/StackFrame.h>
#include <JavaScriptCore/Weak.h>
#include <JavaScriptCore/WeakInlines.h>

using namespace JSC;

extern "C" void ExpectDeferred__onSettledImpl(JSGlobalObject* globalObject, EncodedJSValue deferred);
extern "C" EncodedJSValue ExpectDeferred__pollOnceImpl(JSGlobalObject* globalObject, EncodedJSValue callback, EncodedJSValue check);
extern "C" EncodedJSValue ExpectDeferred__checkPolledImpl(JSGlobalObject* globalObject, EncodedJSValue expectVal, EncodedJSValue callVal, EncodedJSValue value);

namespace Bun {

class JSExpectDeferred final : public JSC::JSDestructibleObject {
public:
    using Base = JSC::JSDestructibleObject;
    static constexpr unsigned StructureFlags = Base::StructureFlags;

    template<typename CellType, JSC::SubspaceAccess>
    static JSC::CompleteSubspace* subspaceFor(JSC::VM& vm)
    {
        return &vm.destructibleObjectSpace();
    }

    DECLARE_INFO;

    static JSC::Structure* createStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSValue prototype)
    {
        return JSC::Structure::create(vm, globalObject, prototype, JSC::TypeInfo(JSC::ObjectType, StructureFlags), info());
    }

    static JSExpectDeferred* create(JSC::VM& vm, JSC::JSGlobalObject* globalObject, void* nativePtr, void (*finalizer)(void*))
    {
        static thread_local JSC::Weak<JSC::Structure> cachedStructure;
        JSC::Structure* structure = cachedStructure.get();
        if (!structure || structure->globalObject() != globalObject || &structure->vm() != &vm) {
            structure = createStructure(vm, globalObject, globalObject->objectPrototype());
            cachedStructure = JSC::Weak<JSC::Structure>(structure);
        }
        auto* cell = new (NotNull, JSC::allocateCell<JSExpectDeferred>(vm)) JSExpectDeferred(vm, structure, nativePtr, finalizer);
        cell->finishCreation(vm);
        return cell;
    }

    static void destroy(JSC::JSCell* cell)
    {
        static_cast<JSExpectDeferred*>(cell)->~JSExpectDeferred();
    }

    template<typename Visitor>
    static void visitChildrenImpl(JSC::JSCell* cell, Visitor& visitor)
    {
        auto* thisObject = static_cast<JSExpectDeferred*>(cell);
        ASSERT_GC_OBJECT_INHERITS(thisObject, info());
        Base::visitChildren(thisObject, visitor);
        visitor.append(thisObject->m_awaited);
        visitor.append(thisObject->m_journal);
        visitor.append(thisObject->m_expect);
        visitor.append(thisObject->m_call);
        visitor.append(thisObject->m_promise);
        visitor.append(thisObject->m_callSite);
    }

    static void visitChildren(JSC::JSCell* cell, JSC::SlotVisitor& visitor) { visitChildrenImpl(cell, visitor); }
    static void visitChildren(JSC::JSCell* cell, JSC::AbstractSlotVisitor& visitor) { visitChildrenImpl(cell, visitor); }

    void* nativePtr() const { return m_nativePtr; }

    JSC::WriteBarrier<JSC::Unknown> m_awaited;
    JSC::WriteBarrier<JSC::Unknown> m_journal;
    JSC::WriteBarrier<JSC::Unknown> m_expect;
    JSC::WriteBarrier<JSC::Unknown> m_call;
    JSC::WriteBarrier<JSC::Unknown> m_promise;
    JSC::WriteBarrier<JSC::Unknown> m_callSite;

private:
    JSExpectDeferred(JSC::VM& vm, JSC::Structure* structure, void* nativePtr, void (*finalizer)(void*))
        : Base(vm, structure)
        , m_nativePtr(nativePtr)
        , m_finalizer(finalizer)
    {
    }

    ~JSExpectDeferred()
    {
        if (m_nativePtr && m_finalizer) {
            m_finalizer(m_nativePtr);
            m_nativePtr = nullptr;
        }
    }

    void* m_nativePtr { nullptr };
    void (*m_finalizer)(void*) { nullptr };
};

const JSC::ClassInfo JSExpectDeferred::s_info = { "ExpectDeferred"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSExpectDeferred) };

// visitChildren defined inline in JSExpectDeferred

} // namespace Bun

extern "C" void ExpectDeferred__callWhenSettled(JSGlobalObject* globalObject, EncodedJSValue promise, EncodedJSValue function, EncodedJSValue deferred)
{
    JSValue callback = JSValue::decode(function);
    uncheckedDowncast<JSPromise>(JSValue::decode(promise))->performPromiseThenWithContext(getVM(globalObject), globalObject, callback, callback, jsUndefined(), JSValue::decode(deferred));
}

// `promise.then(onFulfilled)` without going through Promise.prototype, which user code can patch.
extern "C" EncodedJSValue ExpectDeferred__then(JSGlobalObject* globalObject, EncodedJSValue promise, EncodedJSValue onFulfilled)
{
    auto& vm = getVM(globalObject);
    auto* result = JSPromise::create(vm, globalObject->promiseStructure());
    uncheckedDowncast<JSPromise>(JSValue::decode(promise))->performPromiseThen(vm, globalObject, JSValue::decode(onFulfilled), jsUndefined(), result);
    return JSValue::encode(result);
}

extern "C" EncodedJSValue ExpectDeferred__takeThrown(JSGlobalObject* globalObject)
{
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(getVM(globalObject));
    auto* exception = scope.exception();
    if (!exception)
        return {};
    JSValue thrown = exception->value();
    if (!dynamicDowncast<Bun::JSExpectDeferred>(thrown))
        return {};
    (void)scope.tryClearException();
    return JSValue::encode(thrown);
}

extern "C" void ExpectDeferred__setCauseIfNone(JSGlobalObject* globalObject, EncodedJSValue error, EncodedJSValue cause)
{
    auto& vm = getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    auto* object = JSValue::decode(error).getObject();
    if (!object)
        return;
    JSValue existing = object->get(globalObject, vm.propertyNames->cause);
    if (!scope.exception() && existing.isUndefinedOrNull()) {
        PutPropertySlot slot(object);
        object->methodTable()->put(object, globalObject, vm.propertyNames->cause, JSValue::decode(cause), slot);
    }
    if (scope.exception())
        (void)scope.tryClearException();
}

extern "C" bool ExpectDeferred__isHandled(EncodedJSValue promise)
{
    auto* jsPromise = dynamicDowncast<JSPromise>(JSValue::decode(promise));
    return jsPromise ? jsPromise->isHandled() : false;
}

// A JSC::Exception, because unlike an Error it keeps its stack frames' code alive.
extern "C" EncodedJSValue ExpectDeferred__captureCallSite(JSGlobalObject* globalObject)
{
    return JSValue::encode(JSC::Exception::create(getVM(globalObject), jsUndefined()));
}

// Rewrites `error`'s stack as if the matcher had thrown synchronously at `callSite`.
extern "C" void ExpectDeferred__continueStackAt(JSGlobalObject* globalObject, EncodedJSValue encodedError, EncodedJSValue callSite)
{
    auto* error = dynamicDowncast<ErrorInstance>(JSValue::decode(encodedError));
    if (!error || error->hasMaterializedErrorInfo())
        return;
    auto* siteException = dynamicDowncast<JSC::Exception>(JSValue::decode(callSite));
    if (!siteException)
        return;
    Vector<StackFrame> frames;
    if (auto* thrownFrom = error->stackTrace()) {
        size_t insideMatcher = 0;
        for (size_t i = 0; i < thrownFrom->size(); i++) {
            if (thrownFrom->at(i).hasLineAndColumnInfo() && !thrownFrom->at(i).isAsyncFrame())
                insideMatcher = i + 1;
        }
        frames.append(thrownFrom->span().first(insideMatcher));
    }
    frames.appendVector(siteException->stack());
    frames.shrink(std::min<size_t>(frames.size(), globalObject->stackTraceLimit().value_or(0)));
    error->setStackFrames(getVM(globalObject), WTF::move(frames));
}

extern "C" void ExpectDeferred__location(JSGlobalObject* globalObject, EncodedJSValue callSite, BunString* outSourceURL, unsigned* outLine, unsigned* outColumn)
{
    auto& vm = getVM(globalObject);
    auto* siteException = dynamicDowncast<JSC::Exception>(JSValue::decode(callSite));
    if (!siteException)
        return;
    for (const StackFrame& frame : siteException->stack()) {
        if (Zig::isImplementationVisibilityPrivate(frame) || !frame.hasLineAndColumnInfo())
            continue;
        LineColumn lineColumn = frame.computeLineAndColumn();
        ZigStackFrame remapped;
        remapped.position.line_zero_based = OrdinalNumber::fromOneBasedInt(lineColumn.line).zeroBasedInt();
        remapped.position.column_zero_based = OrdinalNumber::fromOneBasedInt(lineColumn.column).zeroBasedInt();
        remapped.source_url = Bun::toStringRef(Zig::sourceURL(vm, frame));
        Bun__remapStackFramePositions(Bun::vm(globalObject), &remapped, 1);
        *outSourceURL = Bun::toStringRef(remapped.source_url.toWTFString());
        *outLine = OrdinalNumber::fromZeroBasedInt(remapped.position.line_zero_based).oneBasedInt();
        *outColumn = OrdinalNumber::fromZeroBasedInt(remapped.position.column_zero_based).oneBasedInt();
        return;
    }
}

// ---------------------------------------------------------------------------
// Bun__ExpectDeferred__* host bindings & JSExpectDeferred GC cell accessors
// ---------------------------------------------------------------------------

extern "C" EncodedJSValue Bun__ExpectDeferred__toJs(void* nativePtr, JSGlobalObject* globalObject, void (*finalizer)(void*))
{
    auto& vm = getVM(globalObject);
    auto* cell = Bun::JSExpectDeferred::create(vm, globalObject, nativePtr, finalizer);
    return JSValue::encode(cell);
}

extern "C" void* Bun__ExpectDeferred__fromJs(EncodedJSValue val)
{
    auto* cell = dynamicDowncast<Bun::JSExpectDeferred>(JSValue::decode(val));
    return cell ? cell->nativePtr() : nullptr;
}

#define DEFINE_EXPECT_DEFERRED_SLOT(SlotName, MemberName)                                                               \
    extern "C" bool Bun__ExpectDeferred__##SlotName##GetCached(EncodedJSValue deferred, EncodedJSValue* outVal)         \
    {                                                                                                                   \
        auto* cell = dynamicDowncast<Bun::JSExpectDeferred>(JSValue::decode(deferred));                                 \
        if (!cell)                                                                                                      \
            return false;                                                                                               \
        JSValue v = cell->MemberName.get();                                                                             \
        if (!v)                                                                                                         \
            return false;                                                                                               \
        *outVal = JSValue::encode(v);                                                                                   \
        return true;                                                                                                    \
    }                                                                                                                   \
    extern "C" void Bun__ExpectDeferred__##SlotName##SetCached(EncodedJSValue deferred, JSGlobalObject* globalObject, EncodedJSValue val) \
    {                                                                                                                   \
        auto* cell = dynamicDowncast<Bun::JSExpectDeferred>(JSValue::decode(deferred));                                 \
        if (!cell)                                                                                                      \
            return;                                                                                                     \
        auto& vm = getVM(globalObject);                                                                                 \
        JSValue decoded = JSValue::decode(val);                                                                         \
        if (!decoded)                                                                                                   \
            cell->MemberName.clear();                                                                                   \
        else                                                                                                            \
            cell->MemberName.set(vm, cell, decoded);                                                                    \
    }

DEFINE_EXPECT_DEFERRED_SLOT(awaited, m_awaited)
DEFINE_EXPECT_DEFERRED_SLOT(journal, m_journal)
DEFINE_EXPECT_DEFERRED_SLOT(expect, m_expect)
DEFINE_EXPECT_DEFERRED_SLOT(call, m_call)
DEFINE_EXPECT_DEFERRED_SLOT(promise, m_promise)
DEFINE_EXPECT_DEFERRED_SLOT(callSite, m_callSite)

#undef DEFINE_EXPECT_DEFERRED_SLOT

extern "C" {
JSC_DEFINE_HOST_FUNCTION(Bun__ExpectDeferred__onSettled, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    EncodedJSValue deferred = JSValue::encode(callFrame->argument(1));
    ExpectDeferred__onSettledImpl(globalObject, deferred);
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(Bun__ExpectDeferred__pollOnce, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    EncodedJSValue callback = JSValue::encode(callFrame->argument(0));
    EncodedJSValue check = JSValue::encode(callFrame->argument(1));
    return ExpectDeferred__pollOnceImpl(globalObject, callback, check);
}

JSC_DEFINE_HOST_FUNCTION(Bun__ExpectDeferred__checkPolled, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    EncodedJSValue expectVal = JSValue::encode(callFrame->argument(0));
    EncodedJSValue callVal = JSValue::encode(callFrame->argument(1));
    EncodedJSValue value = JSValue::encode(callFrame->argument(2));
    return ExpectDeferred__checkPolledImpl(globalObject, expectVal, callVal, value);
}
}

extern "C" EncodedJSValue Bun__ExpectDeferred__createPrivateFunction(JSGlobalObject* globalObject, JSC::NativeFunction func)
{
    auto& vm = getVM(globalObject);
    return JSValue::encode(JSC::JSFunction::create(vm, globalObject, 2, String(), func, JSC::ImplementationVisibility::Private));
}

extern "C" EncodedJSValue Bun__ExpectDeferred__bindFunction(
    JSGlobalObject* globalObject,
    EncodedJSValue calleeVal,
    EncodedJSValue thisVal,
    const EncodedJSValue* argsPtr,
    size_t argsLen,
    bool keepName)
{
    auto& vm = getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* target = JSValue::decode(calleeVal).getObject();
    if (!target)
        return {};
    MarkedArgumentBuffer boundArgs;
    for (size_t i = 0; i < argsLen; i++) {
        boundArgs.append(JSValue::decode(argsPtr[i]));
    }
    JSString* nameString = nullptr;
    if (keepName) {
        JSValue nameVal = target->get(globalObject, vm.propertyNames->name);
        RETURN_IF_EXCEPTION(scope, {});
        if (nameVal.isString()) {
            nameString = asString(nameVal);
        }
    }
    auto* bound = JSC::JSBoundFunction::create(
        vm,
        globalObject,
        target,
        JSValue::decode(thisVal),
        boundArgs,
        0,
        nameString,
        makeSource(String(), SourceOrigin(), SourceTaintedOrigin::Untainted));
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(bound);
}

extern "C" bool Bun__ExpectDeferred__calleeNameEquals(
    JSGlobalObject* globalObject,
    EncodedJSValue calleeVal,
    const char* namePtr,
    size_t nameLen)
{
    auto& vm = getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* obj = JSValue::decode(calleeVal).getObject();
    if (!obj)
        return false;
    JSValue nameVal = obj->get(globalObject, vm.propertyNames->name);
    if (scope.exception()) {
        (void)scope.tryClearException();
        return false;
    }
    if (!nameVal.isString())
        return false;
    WTF::String str = asString(nameVal)->value(globalObject);
    if (scope.exception()) {
        (void)scope.tryClearException();
        return false;
    }
    return str == WTF::StringView(std::span<const Latin1Character>(reinterpret_cast<const Latin1Character*>(namePtr), nameLen));
}
