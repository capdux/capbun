#include "root.h"

#include "headers-handwritten.h"
#include "JavaScriptCore/JSGlobalObject.h"
#include "ModuleLoader.h"
#include "ModuleGraph.h"
#include "JavaScriptCore/Identifier.h"
#include "ZigGlobalObject.h"
#include "CodeGenerationFromStrings.h"
#include <JavaScriptCore/JSCInlines.h>
#include <JavaScriptCore/JSNativeStdFunction.h>
#include <JavaScriptCore/JSCJSValueInlines.h>
#include <JavaScriptCore/JSPromise.h>
#include <JavaScriptCore/JSCast.h>
#include <JavaScriptCore/AbstractModuleRecord.h>
#include <JavaScriptCore/JSInternalFieldObjectImpl.h>

#include "ZigSourceProvider.h"

#include <JavaScriptCore/JSSourceCode.h>
#include <JavaScriptCore/Weak.h>
#include <JavaScriptCore/WeakInlines.h>
#include <JavaScriptCore/JSString.h>
#include <JavaScriptCore/ObjectConstructor.h>
#include <JavaScriptCore/OptionsList.h>
#include <JavaScriptCore/ParserError.h>
#include <JavaScriptCore/ScriptExecutable.h>
#include <JavaScriptCore/SourceOrigin.h>
#include <JavaScriptCore/StackFrame.h>
#include <JavaScriptCore/StackVisitor.h>
#include <JavaScriptCore/JSONObject.h>

#include "EventEmitter.h"
#include "JSEventEmitter.h"

#include <JavaScriptCore/JSModuleLoader.h>
#include <JavaScriptCore/ModuleRegistryEntry.h>
#include <JavaScriptCore/Completion.h>
#include <JavaScriptCore/JSModuleNamespaceObject.h>
#include <JavaScriptCore/JSMap.h>
#include <JavaScriptCore/JSMapInlines.h>

#include "../modules/ObjectModule.h"
#include "JSCommonJSModule.h"
#include "IsolatedModuleCache.h"
#if ENABLE(AOT)
#include "BunCompiledModules.h"
#endif
#include "../modules/_NativeModule.h"

#include "JSCommonJSExtensions.h"

#include "BunProcess.h"

namespace Bun {
using namespace JSC;
using namespace Zig;
using namespace WebCore;

class ResolvedSourceCodeHolder {
public:
    ResolvedSourceCodeHolder(ErrorableResolvedSource* res_)
        : res(res_)
    {
    }

    ~ResolvedSourceCodeHolder()
    {
        if (res->success && res->result.value.source_code.tag == BunStringTag::WTFStringImpl && res->result.value.needsDeref) {
            res->result.value.needsDeref = false;
            res->result.value.source_code.impl.wtf->deref();
        }
    }

    ErrorableResolvedSource* res;
};

extern "C" BunLoaderType Bun__getDefaultLoader(JSC::JSGlobalObject*, BunString* specifier);

static JSC::JSPromise* rejectedInternalPromise(JSC::JSGlobalObject* globalObject, JSC::JSValue value)
{
    auto& vm = JSC::getVM(globalObject);
    JSPromise* promise = JSPromise::create(vm, globalObject->promiseStructure());
    auto scope = DECLARE_THROW_SCOPE(vm);
    scope.throwException(globalObject, value);
    return promise->rejectWithCaughtException(vm, scope);
}

static JSC::JSPromise* resolvedInternalPromise(JSC::JSGlobalObject* globalObject, JSC::JSValue value)
{
    auto& vm = JSC::getVM(globalObject);
    JSPromise* promise = JSPromise::create(vm, globalObject->promiseStructure());
    promise->fulfill(vm, value);
    return promise;
}

JSC::JSObject* appendInternalModuleExports(Zig::GlobalObject* globalObject, JSC::JSObject* object, Vector<JSC::Identifier, 4>& exportNames, JSC::MarkedArgumentBuffer& exportValues)
{
    auto& vm = JSC::getVM(globalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);

    JSC::EnsureStillAliveScope stillAlive(object);

    PropertyNameArrayBuilder properties(vm, PropertyNameMode::Strings, PrivateSymbolMode::Exclude);
    object->getOwnPropertyNames(object, globalObject, properties, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(throwScope, nullptr);

    auto len = properties.size() + 1;
    exportNames.reserveCapacity(len);
    exportValues.ensureCapacity(len);

    bool hasDefault = false;

    for (auto& entry : properties) {
        if (entry == vm.propertyNames->defaultKeyword) [[unlikely]] {
            hasDefault = true;
        }
        exportNames.append(entry);

        JSValue value = object->get(globalObject, entry);
        RETURN_IF_EXCEPTION(throwScope, nullptr);
        exportValues.append(value);
    }

    if (!hasDefault) {
        exportNames.append(vm.propertyNames->defaultKeyword);
        exportValues.append(object);
    }

    return nullptr;
}

// Converts an object from InternalModuleRegistry into { ...obj, default: obj }
static JSC::SyntheticSourceProvider::SyntheticSourceGenerator generateInternalModuleSourceCode(JSC::JSGlobalObject* globalObject, InternalModuleRegistry::Field moduleId)
{
    return [moduleId](JSC::JSGlobalObject* lexicalGlobalObject,
               JSC::Identifier moduleKey,
               Vector<JSC::Identifier, 4>& exportNames,
               JSC::MarkedArgumentBuffer& exportValues) -> void {
        auto& vm = JSC::getVM(lexicalGlobalObject);
        GlobalObject* globalObject = uncheckedDowncast<GlobalObject>(lexicalGlobalObject);
        auto throwScope = DECLARE_THROW_SCOPE(vm);

        JSValue requireResult = globalObject->internalModuleRegistry()->requireId(globalObject, vm, moduleId);
        RETURN_IF_EXCEPTION(throwScope, void());
        auto* object = requireResult.getObject();
        ASSERT_WITH_MESSAGE(object, "Expected object from requireId %s", makeUTF8CString(moduleKey.string().string()).legacyCStringPointer());

        appendInternalModuleExports(globalObject, object, exportNames, exportValues);
        RETURN_IF_EXCEPTION(throwScope, void());
    };
}

static OnLoadResult handleOnLoadObjectResult(Zig::GlobalObject* globalObject, JSC::JSObject* object)
{
    OnLoadResult result {};
    result.type = OnLoadResultTypeObject;
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto& builtinNames = WebCore::builtinNames(vm);
    auto exportsValue = object->getIfPropertyExists(globalObject, builtinNames.exportsPublicName());
    if (scope.exception()) [[unlikely]] {
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        return result;
    }
    if (exportsValue) {
        if (exportsValue.isObject()) {
            result.value.object = exportsValue;
            return result;
        }
    }

    scope.throwException(globalObject, createTypeError(globalObject, "\"object\" loader must return an \"exports\" object"_s));
    result.type = OnLoadResultTypeError;
    result.value.error = scope.exception();
    (void)scope.tryClearException();
    return result;
}

JSC::JSPromise* PendingVirtualModuleResult::internalPromise()
{
    return uncheckedDowncast<JSC::JSPromise>(internalField(2).get());
}

const ClassInfo PendingVirtualModuleResult::s_info = { "PendingVirtualModule"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(PendingVirtualModuleResult) };

PendingVirtualModuleResult* PendingVirtualModuleResult::create(VM& vm, Structure* structure)
{
    PendingVirtualModuleResult* mod = new (NotNull, allocateCell<PendingVirtualModuleResult>(vm)) PendingVirtualModuleResult(vm, structure);
    return mod;
}
Structure* PendingVirtualModuleResult::createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
{
    return Structure::create(vm, globalObject, prototype, TypeInfo(ObjectType, StructureFlags), info());
}

PendingVirtualModuleResult::PendingVirtualModuleResult(VM& vm, Structure* structure)
    : Base(vm, structure)
{
}

void PendingVirtualModuleResult::finishCreation(VM& vm, const WTF::String& specifier, const WTF::String& referrer)
{
    Base::finishCreation(vm);
    Base::internalField(0).set(vm, this, JSC::jsString(vm, specifier));
    Base::internalField(1).set(vm, this, JSC::jsString(vm, referrer));
    Base::internalField(2).set(vm, this, JSC::JSPromise::create(vm, globalObject()->promiseStructure()));
}

template<typename Visitor>
void PendingVirtualModuleResult::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    auto* thisObject = uncheckedDowncast<PendingVirtualModuleResult>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitChildren(thisObject, visitor);
}

DEFINE_VISIT_CHILDREN(PendingVirtualModuleResult);

PendingVirtualModuleResult* PendingVirtualModuleResult::create(JSC::JSGlobalObject* globalObject, const WTF::String& specifier, const WTF::String& referrer, bool wasModuleLock)
{
    auto* virtualModule = create(globalObject->vm(), static_cast<Zig::GlobalObject*>(globalObject)->pendingVirtualModuleResultStructure());
    virtualModule->finishCreation(globalObject->vm(), specifier, referrer);
    virtualModule->wasModuleMock = wasModuleLock;
    return virtualModule;
}

OnLoadResult handleOnLoadResultNotPromise(Zig::GlobalObject* globalObject, JSC::JSValue objectValue, BunString* specifier, bool wasModuleMock)
{
    OnLoadResult result = {};
    result.type = OnLoadResultTypeError;
    auto& vm = JSC::getVM(globalObject);
    result.value.error = JSC::jsUndefined();
    auto scope = DECLARE_THROW_SCOPE(vm);
    BunLoaderType loader = Bun__getDefaultLoader(globalObject, specifier);

    if (JSC::Exception* exception = dynamicDowncast<JSC::Exception>(objectValue)) {
        result.value.error = exception->value();
        scope.release();
        return result;
    }

    if (wasModuleMock) {
        if (!objectValue.isObject()) {
            result.value.error = JSC::createTypeError(globalObject, "mock(module, fn) requires a function that returns an object"_s);
            result.type = OnLoadResultTypeError;
            return result;
        }
        result.type = OnLoadResultTypeObject;
        result.value.object = objectValue;
        return result;
    }

    JSC::JSObject* object = objectValue.getObject();
    if (!object) [[unlikely]] {
        scope.throwException(globalObject, JSC::createError(globalObject, "Expected module mock to return an object"_s));
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        result.type = OnLoadResultTypeError;
        return result;
    }

    auto loaderValue = object->getIfPropertyExists(globalObject, JSC::Identifier::fromString(vm, "loader"_s));
    if (scope.exception()) [[unlikely]] {
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        return result;
    }
    if (loaderValue) {
        if (!loaderValue.isUndefinedOrNull()) {
            // If a loader is passed, we must validate it
            loader = BunLoaderTypeNone;

            JSC::JSString* loaderJSString = loaderValue.toStringOrNull(globalObject);
            if (auto ex = scope.exception()) [[unlikely]] {
                result.value.error = ex;
                (void)scope.tryClearException();
                return result;
            }
            if (loaderJSString) {
                WTF::String loaderString = loaderJSString->value(globalObject);
                if (loaderString == "js"_s) {
                    loader = BunLoaderTypeJS;
                } else if (loaderString == "object"_s) {
                    RELEASE_AND_RETURN(scope, handleOnLoadObjectResult(globalObject, object));
                } else if (loaderString == "jsx"_s) {
                    loader = BunLoaderTypeJSX;
                } else if (loaderString == "ts"_s) {
                    loader = BunLoaderTypeTS;
                } else if (loaderString == "tsx"_s) {
                    loader = BunLoaderTypeTSX;
                } else if (loaderString == "json"_s) {
                    loader = BunLoaderTypeJSON;
                } else if (loaderString == "toml"_s) {
                    loader = BunLoaderTypeTOML;
                } else if (loaderString == "yaml"_s) {
                    loader = BunLoaderTypeYAML;
                } else if (loaderString == "md"_s) {
                    loader = BunLoaderTypeMD;
                } else if (loaderString == "xml"_s) {
                    loader = BunLoaderTypeXML;
                }
            }
        }
    }

    if (loader == BunLoaderTypeNone) [[unlikely]] {
        throwException(globalObject, scope, createError(globalObject, "Expected loader to be one of \"js\", \"jsx\", \"object\", \"ts\", \"tsx\", \"toml\", \"yaml\", \"json\", \"xml\", or \"md\""_s));
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        return result;
    }

    result.value.sourceText.loader = loader;
    result.value.sourceText.value = JSValue {};
    result.value.sourceText.string = {};

    auto contentsValue = object->getIfPropertyExists(globalObject, JSC::Identifier::fromString(vm, "contents"_s));
    if (scope.exception()) [[unlikely]] {
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        return result;
    }
    if (contentsValue) {
        if (contentsValue.isString()) {
            if (JSC::JSString* contentsJSString = contentsValue.toStringOrNull(globalObject)) {
                result.value.sourceText.string = Zig::toZigString(contentsJSString, globalObject);
                result.value.sourceText.value = contentsValue;
            }
        } else if (JSC::JSArrayBufferView* view = dynamicDowncast<JSC::JSArrayBufferView>(contentsValue)) {
            result.value.sourceText.string = ZigString { reinterpret_cast<const unsigned char*>(view->vector()), view->byteLength() };
            result.value.sourceText.value = contentsValue;
        }
    }

    if (result.value.sourceText.value.isEmpty()) [[unlikely]] {
        throwException(globalObject, scope, createError(globalObject, "Expected \"contents\" to be a string or an ArrayBufferView"_s));
        result.value.error = scope.exception();
        (void)scope.tryClearException();
        return result;
    }

    result.type = OnLoadResultTypeCode;
    return result;
}

static OnLoadResult handleOnLoadResult(Zig::GlobalObject* globalObject, JSC::JSValue objectValue, BunString* specifier, bool wasModuleMock = false)
{
    if (dynamicDowncast<JSC::JSPromise>(objectValue)) {
        OnLoadResult result = {};
        result.type = OnLoadResultTypePromise;
        result.value.promise = objectValue;
        result.wasMock = wasModuleMock;
        return result;
    }

    return handleOnLoadResultNotPromise(globalObject, objectValue, specifier, wasModuleMock);
}

template<bool allowPromise>
static JSValue fetchESMSourceCode(
    Zig::GlobalObject* globalObject,
    JSC::JSString* specifierJS,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer,
    BunString* typeAttribute,
    const CodeString* pluginContents = nullptr);

template<bool allowPromise>
static JSValue handleVirtualModuleResult(
    Zig::GlobalObject* globalObject,
    JSValue virtualModuleResult,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer,
    bool wasModuleMock = false,
    JSCommonJSModule* commonJSModule = nullptr,
    JSC::JSString* specifierJS = nullptr,
    BunString* typeAttribute = nullptr)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSObject* moduleMock = wasModuleMock ? virtualModuleResult.getObject() : nullptr;
    if (wasModuleMock && moduleMock) {
        if (commonJSModule && Bun::canRequireOriginalOfModuleMock(globalObject, moduleMock)) {
            JSValue exports = Bun::requireOriginalOfModuleMock(globalObject, moduleMock);
            RETURN_IF_EXCEPTION(scope, {});
            commonJSModule->setExportsObject(exports);
            commonJSModule->hasEvaluated = true;
            JSC__JSMap__remove(globalObject->requireMap(), globalObject, JSValue::encode(commonJSModule->filename()));
            RETURN_IF_EXCEPTION(scope, {});
            return commonJSModule;
        }
        JSC::JSPromise* pending = Bun::runModuleMock(globalObject, moduleMock, specifier->toWTFString(BunString::ZeroCopy), !allowPromise || commonJSModule);
        RETURN_IF_EXCEPTION(scope, {});
        if (pending)
            virtualModuleResult = pending;
    }
    auto onLoadResult = handleOnLoadResult(globalObject, virtualModuleResult, specifier, wasModuleMock);
    RETURN_IF_EXCEPTION(scope, {});
    ResolvedSourceCodeHolder sourceCodeHolder(res);

    const auto reject = [&](JSC::JSValue exception) -> JSValue {
        if constexpr (allowPromise) {
            return rejectedInternalPromise(globalObject, exception);
        } else {
            throwException(globalObject, scope, exception);
            return exception;
        }
    };

    [[maybe_unused]] const auto resolve = [&](JSValue code) -> JSValue {
        res->success = true;
        if constexpr (allowPromise) {
            scope.release();
            return resolvedInternalPromise(globalObject, code);
        } else {
            return code;
        }
    };

    const auto rejectOrResolve = [&](JSValue code) -> JSValue {
        if (auto* exception = scope.exception()) {
            if constexpr (allowPromise) {
                (void)scope.tryClearException();
                RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
            } else {
                return exception;
            }
        }

        res->success = true;

        if constexpr (allowPromise) {
            scope.release();
            return resolvedInternalPromise(globalObject, code);
        } else {
            return code;
        }
    };

    switch (onLoadResult.type) {
    case OnLoadResultTypeCode: {
        if (commonJSModule) {
            JSC::JSValue specVal = specifierJS ? JSC::JSValue(specifierJS) : JSC::JSValue(JSC::jsString(vm, specifier->toWTFString(BunString::ZeroCopy)));
            RELEASE_AND_RETURN(scope, fetchCommonJSModuleNonBuiltin<false>(globalObject->bunVM(), vm, globalObject, specifier, specVal, referrer, typeAttribute, res, commonJSModule, specifier->toWTFString(BunString::ZeroCopy), BunLoaderTypeNone, scope, &onLoadResult.value.sourceText));
        }
        JSC::JSString* specStr = specifierJS ? specifierJS : JSC::jsString(vm, specifier->toWTFString(BunString::ZeroCopy));
        RELEASE_AND_RETURN(scope, fetchESMSourceCode<allowPromise>(globalObject, specStr, res, specifier, referrer, typeAttribute, &onLoadResult.value.sourceText));
    }
    case OnLoadResultTypeError: {
        RELEASE_AND_RETURN(scope, reject(onLoadResult.value.error));
    }

    case OnLoadResultTypeObject: {
        JSC::JSObject* object = onLoadResult.value.object.getObject();
        JSC::JSObject* exportsObject = wasModuleMock ? Bun::resultOfModuleMock(object) : object;
        if (commonJSModule && exportsObject) {
            if (auto* mockedCommonJSModule = wasModuleMock ? dynamicDowncast<JSCommonJSModule>(exportsObject) : nullptr) {
                commonJSModule->setExportsObject(mockedCommonJSModule->exportsObject());
                commonJSModule->hasEvaluated = true;
                return commonJSModule;
            }
            const auto& __esModuleIdentifier = vm.propertyNames->__esModule;
            auto esModuleValue = exportsObject->getIfPropertyExists(globalObject, __esModuleIdentifier);
            if (scope.exception()) [[unlikely]] {
                RELEASE_AND_RETURN(scope, reject(scope.exception()));
            }
            if (esModuleValue && esModuleValue.toBoolean(globalObject)) {
                auto defaultValue = exportsObject->getIfPropertyExists(globalObject, vm.propertyNames->defaultKeyword);
                if (scope.exception()) [[unlikely]] {
                    RELEASE_AND_RETURN(scope, reject(scope.exception()));
                }
                if (defaultValue && !defaultValue.isUndefined()) {
                    commonJSModule->setExportsObject(defaultValue);
                    commonJSModule->hasEvaluated = true;
                    return commonJSModule;
                }
            }
            if (wasModuleMock) {
                commonJSModule->setExportsObject(exportsObject);
                commonJSModule->hasEvaluated = true;
                return commonJSModule;
            }
        }

        if (wasModuleMock) {
            JSSourceCode* source = Bun::sourceCodeOfModuleMock(globalObject, object, specifier->toWTFString(), typeAttribute ? typeAttribute->toWTFString() : String());
            RELEASE_AND_RETURN(scope, rejectOrResolve(source));
        }

        RELEASE_AND_RETURN(scope, rejectOrResolve(createObjectModuleSourceCode(vm, object, specifier->toWTFString(BunString::ZeroCopy))));
    }

    case OnLoadResultTypePromise: {
        JSC::JSPromise* promise = uncheckedDowncast<JSC::JSPromise>(onLoadResult.value.promise);
        JSFunction* performPromiseThenFunction = globalObject->performPromiseThenFunction();
        auto callData = JSC::getCallData(performPromiseThenFunction);
        ASSERT(callData.type != CallData::Type::None);
        auto specifierString = specifier->toWTFString(BunString::ZeroCopy);
        auto referrerString = referrer->toWTFString(BunString::ZeroCopy);
        PendingVirtualModuleResult* pendingModule = PendingVirtualModuleResult::create(globalObject, specifierString, referrerString, wasModuleMock);
        if (moduleMock)
            pendingModule->internalField(PendingVirtualModuleResult::ModuleMock).set(vm, pendingModule, moduleMock);
        JSC::JSPromise* internalPromise = pendingModule->internalPromise();
        MarkedArgumentBuffer arguments;
        arguments.append(promise);
        arguments.append(globalObject->thenable(jsFunctionOnLoadObjectResultResolve));
        arguments.append(globalObject->thenable(jsFunctionOnLoadObjectResultReject));
        arguments.append(jsUndefined());
        arguments.append(pendingModule);
        ASSERT(!arguments.hasOverflowed());
        JSC::profiledCall(globalObject, ProfilingReason::Microtask, performPromiseThenFunction, callData, jsUndefined(), arguments);
        RETURN_IF_EXCEPTION(scope, {});
        return internalPromise;
    }
    default: {
        __builtin_unreachable();
    }
    }
}

// Tracks pending async transpilation promises returned by Bun__transpileFile
// in fetchESMSourceCodeAsync, keyed by (globalObject, specifier). When a
// synchronous require() races with an in-flight static `import` of the same
// module, hostLoadImportedModule has already called m_fetchPromise->pipeFrom()
// on this embedder promise (which sets isFirstResolvingFunctionCalled on
// m_fetchPromise, making entry->provideFetch() a no-op). Resolving the pending
// embedder promise directly lets pipeFrom drive the entire JSC loader pipeline
// synchronously without double-fulfilling m_fetchPromise.
struct PendingAsyncFetch {
    JSC::Weak<JSC::JSPromise> promise;
    JSC::Strong<Bun::JSModuleGraph> graph;
};
using PendingAsyncFetchMap = WTF::HashMap<Zig::GlobalObject*, WTF::HashMap<WTF::String, WTF::Vector<PendingAsyncFetch>>>;
static thread_local PendingAsyncFetchMap* s_pendingAsyncFetches = nullptr;

static PendingAsyncFetchMap& pendingAsyncFetches()
{
    if (!s_pendingAsyncFetches)
        s_pendingAsyncFetches = new PendingAsyncFetchMap();
    return *s_pendingAsyncFetches;
}

static void registerPendingAsyncFetch(Zig::GlobalObject* globalObject, const WTF::String& key, JSC::JSPromise* promise)
{
    if (!globalObject || !promise || key.isEmpty())
        return;
    auto& byKey = pendingAsyncFetches().ensure(globalObject, [] {
        return WTF::HashMap<WTF::String, WTF::Vector<PendingAsyncFetch>>();
    }).iterator->value;
    auto& list = byKey.ensure(key, [] {
        return WTF::Vector<PendingAsyncFetch>();
    }).iterator->value;
    list.removeAllMatching([](const PendingAsyncFetch& w) { return !w.promise; });
    auto* graph = Bun::currentModuleGraph(globalObject);
    list.append(PendingAsyncFetch {
        JSC::Weak<JSC::JSPromise>(promise),
        graph ? JSC::Strong<Bun::JSModuleGraph>(globalObject->vm(), graph) : JSC::Strong<Bun::JSModuleGraph>(),
    });
}

static Bun::JSModuleGraph* unregisterPendingAsyncFetch(Zig::GlobalObject* globalObject, const WTF::String& key, JSC::JSPromise* promise)
{
    if (!s_pendingAsyncFetches || !globalObject || key.isEmpty())
        return nullptr;
    auto globalIt = s_pendingAsyncFetches->find(globalObject);
    if (globalIt == s_pendingAsyncFetches->end())
        return nullptr;
    auto keyIt = globalIt->value.find(key);
    if (keyIt == globalIt->value.end())
        return nullptr;
    Bun::JSModuleGraph* graph = nullptr;
    keyIt->value.removeAllMatching([promise, &graph](const PendingAsyncFetch& w) {
        if (w.promise.get() == promise) {
            graph = w.graph.get();
            return true;
        }
        return !w.promise;
    });
    if (keyIt->value.isEmpty()) {
        globalIt->value.remove(keyIt);
        if (globalIt->value.isEmpty())
            s_pendingAsyncFetches->remove(globalIt);
    }
    return graph;
}

static WTF::Vector<JSC::JSPromise*> takePendingAsyncFetches(Zig::GlobalObject* globalObject, const WTF::String& key)
{
    WTF::Vector<JSC::JSPromise*> result;
    if (!s_pendingAsyncFetches || !globalObject || key.isEmpty())
        return result;
    auto globalIt = s_pendingAsyncFetches->find(globalObject);
    if (globalIt == s_pendingAsyncFetches->end())
        return result;
    auto keyIt = globalIt->value.find(key);
    if (keyIt == globalIt->value.end())
        return result;
    for (auto& w : keyIt->value) {
        if (auto* p = w.promise.get())
            result.append(p);
    }
    globalIt->value.remove(keyIt);
    if (globalIt->value.isEmpty())
        s_pendingAsyncFetches->remove(globalIt);
    return result;
}

extern "C" void Bun__onFulfillAsyncModule(
    Zig::GlobalObject* globalObject,
    JSC::EncodedJSValue encodedPromiseValue,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer)
{
    ResolvedSourceCodeHolder sourceCodeHolder(res);
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSPromise* promise = uncheckedDowncast<JSC::JSPromise>(JSC::JSValue::decode(encodedPromiseValue));

    Bun::JSModuleGraph* graph = unregisterPendingAsyncFetch(globalObject, specifier->toWTFString(BunString::ZeroCopy), promise);
    Bun::ModuleGraphContextScope graphScope(globalObject, graph);

    // If a synchronous require() already resolved this embedder fetch promise,
    // do not resolve or reject it a second time.
    if (promise->status() != JSC::JSPromise::Status::Pending) {
        return;
    }

    if (!res->success) {
        RELEASE_AND_RETURN(scope, promise->reject(vm, JSValue::decode(res->result.err.value)));
    }

    auto* specifierValue = Bun::toJS(globalObject, *specifier);
    RETURN_IF_EXCEPTION(scope, );

    // The new C++ module loader does not create a registry entry until *after*
    // this fetch promise resolves (provideFetch runs inside the
    // ModuleLoadTopSettled microtask). Two concurrent dynamic imports of the
    // same key therefore each get their own embedder fetch promise, and the
    // loser of that race must still resolve so its loadModule chain can reach
    // the (idempotent) provideFetch and reuse the already-loaded record.
    // The old #6946/#12910 short-circuit was for the JS loader's *shared*
    // entry.fetch promise; under the new loader returning here would strand
    // the loser's promise pending forever.
    //
    // FIXME(module-loader): the loser still re-transpiled the file. The right
    // fix is for JSModuleLoader::loadModule to ensureRegistered() *before*
    // calling fetch so concurrent importers share the entry's fetchPromise
    // instead of each round-tripping through the embedder.

    if (res->result.value.isCommonJSModule) {
        auto created = Bun::createCommonJSModule(globalObject, specifierValue, res->result.value);
        EXCEPTION_ASSERT(created.has_value() == !scope.exception());
        if (created.has_value()) {
            JSSourceCode* code = JSSourceCode::create(vm, WTF::move(created.value()));
            promise->resolve(globalObject, vm, code);
            scope.assertNoExceptionExceptTermination();
        } else {
            auto* exception = scope.exception();
            if (!vm.isTerminationException(exception)) {
                (void)scope.tryClearException();
                promise->reject(vm, exception);
                scope.assertNoExceptionExceptTermination();
            }
        }
    } else {
        auto provider = Zig::SourceProvider::create(globalObject, res->result.value);
        if (Bun::IsolatedModuleCache::canUse(vm, globalObject->bunVM())) {
            Bun::IsolatedModuleCache::insert(vm, specifier->toWTFString(BunString::ZeroCopy), provider.get());
        }
        promise->resolve(globalObject, vm, JSC::JSSourceCode::create(vm, JSC::SourceCode(WTF::move(provider))));
        scope.assertNoExceptionExceptTermination();
    }
}

static JSValue commonJSExportsOfObjectModule(Zig::GlobalObject* globalObject, JSC::JSObject* object, bool wasModuleMock)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (auto* mockedCommonJSModule = wasModuleMock ? dynamicDowncast<JSCommonJSModule>(object) : nullptr)
        RELEASE_AND_RETURN(scope, mockedCommonJSModule->exportsObject());

    auto esModuleValue = object->getIfPropertyExists(globalObject, vm.propertyNames->__esModule);
    RETURN_IF_EXCEPTION(scope, {});
    if (esModuleValue && esModuleValue.toBoolean(globalObject)) {
        auto defaultValue = object->getIfPropertyExists(globalObject, vm.propertyNames->defaultKeyword);
        RETURN_IF_EXCEPTION(scope, {});
        if (defaultValue && !defaultValue.isUndefined())
            return defaultValue;
    }
    return wasModuleMock ? object : JSValue();
}

JSValue fetchBuiltinModuleWithoutResolution(
    Zig::GlobalObject* globalObject,
    BunString* specifier,
    ErrorableResolvedSource* res)
{
    void* bunVM = globalObject->bunVM();
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    BunString referrer = BunStringEmpty;
    BunString original;
    if (globalObject->onLoadPlugins.hasVirtualModules() && isBunTest) [[unlikely]] {
        if (auto builtin = Bun::builtinModuleOfOriginalKey(specifier->toWTFString(BunString::ZeroCopy))) {
            original = Bun::toStringRef(*builtin);
            specifier = &original;
        } else if (JSValue moduleMock = Bun::findModuleMock(globalObject, specifier); moduleMock && !Bun::hasModuleMockUnsettledAsyncFactory(moduleMock.getObject())) {
            JSC::JSPromise* pending = Bun::runModuleMock(globalObject, moduleMock.getObject(), specifier->toWTFString(BunString::ZeroCopy), true);
            RETURN_IF_EXCEPTION(scope, {});
            JSC::JSObject* result = pending ? nullptr : Bun::resultOfModuleMock(moduleMock.getObject());
            if (!result) {
                JSC::throwException(globalObject, scope, JSC::createError(globalObject, makeString("ERR_REQUIRE_ASYNC_MODULE: "_s, specifier->toWTFString(BunString::ZeroCopy))));
                return {};
            }
            if (res)
                res->success = true;
            JSValue exports = commonJSExportsOfObjectModule(globalObject, result, true);
            RETURN_IF_EXCEPTION(scope, {});
            return exports;
        }
    }
    if (Bun__fetchBuiltinModule(bunVM, globalObject, specifier, &referrer, res)) {
        if (!res->success) {
            return {};
        }

        auto tag = res->result.value.tag;
        switch (tag) {
        // require("bun")
        case SyntheticModuleType::BunObject: {
            return globalObject->bunObject();
        }
        // require("module"), require("node:module")
        case SyntheticModuleType::NodeModule: {
            return globalObject->m_nodeModuleConstructor.getInitializedOnMainThread(globalObject);
        }
        // require("process"), require("node:process")
        case SyntheticModuleType::NodeProcess: {
            return globalObject->processObject();
        }

        case SyntheticModuleType::ESM: {
            res->success = false;
            RELEASE_AND_RETURN(scope, jsNumber(-1));
        }

        case SyntheticModuleType::ExportDefaultObject: {
            return JSValue::decode(res->result.value.jsvalue_for_export);
        }

        default: {
            if (tag & SyntheticModuleType::InternalModuleRegistryFlag) {
                constexpr auto mask = (SyntheticModuleType::InternalModuleRegistryFlag - 1);
                auto result = globalObject->internalModuleRegistry()->requireId(globalObject, vm, static_cast<InternalModuleRegistry::Field>(tag & mask));
                RETURN_IF_EXCEPTION(scope, {});
                return result;
            } else {
                res->success = false;
                RELEASE_AND_RETURN(scope, jsNumber(-1));
            }
        }
        }
    }
    return {};
}

JSValue resolveAndFetchBuiltinModule(
    Zig::GlobalObject* globalObject,
    BunString* specifier)
{
    void* bunVM = globalObject->bunVM();
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    ErrorableResolvedSource res;
    res.success = false;
    memset(&res.result, 0, sizeof res.result);
    if (Bun__resolveAndFetchBuiltinModule(bunVM, specifier, &res)) {
        ASSERT(res.success);

        auto tag = res.result.value.tag;
        switch (tag) {
        // require("bun")
        case SyntheticModuleType::BunObject: {
            return globalObject->bunObject();
        }
        // require("module"), require("node:module")
        case SyntheticModuleType::NodeModule: {
            return globalObject->m_nodeModuleConstructor.getInitializedOnMainThread(globalObject);
        }
        // require("process"), require("node:process")
        case SyntheticModuleType::NodeProcess: {
            return globalObject->processObject();
        }

        case SyntheticModuleType::ESM: {
            return {};
        }

        default: {
            if (tag & SyntheticModuleType::InternalModuleRegistryFlag) {
                constexpr auto mask = (SyntheticModuleType::InternalModuleRegistryFlag - 1);
                auto result = globalObject->internalModuleRegistry()->requireId(globalObject, vm, static_cast<InternalModuleRegistry::Field>(tag & mask));
                RETURN_IF_EXCEPTION(scope, {});
                return result;
            }

            return {};
        }
        }
    }
    return {};
}

void evaluateCommonJSCustomExtension(
    Zig::GlobalObject* globalObject,
    JSCommonJSModule* target,
    String filename,
    JSValue filenameValue,
    JSValue extension)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (!extension) {
        throwTypeError(globalObject, scope, makeString("require.extension is not a function"_s));
        return;
    }
    JSC::CallData callData = JSC::getCallData(extension.asCell());
    if (callData.type == JSC::CallData::Type::None) {
        throwTypeError(globalObject, scope, makeString("require.extension is not a function"_s));
        return;
    }
    MarkedArgumentBuffer arguments;
    arguments.append(target);
    arguments.append(filenameValue);
    JSC::profiledCall(globalObject, ProfilingReason::API, extension, callData, target, arguments);
    RETURN_IF_EXCEPTION(scope, );
}

static bool hasAlreadyLoadedESMVersionSoWeShouldntTranspileItTwice(JSC::VM& vm, Zig::GlobalObject* globalObject, const WTF::String& specifierWtfString)
{
    auto* entry = globalObject->moduleLoader()->registryEntry(JSC::Identifier::fromString(vm, specifierWtfString));
    return entry && entry->status() >= JSC::ModuleRegistryEntry::Status::Fetched;
}

// JSCommonJSModule::evaluate(ResolvedSource&) would cache plugin contents as the file's own source, so make and cache the provider here.
static RefPtr<JSC::SourceProvider> commonJSProviderOfPluginContents(Zig::GlobalObject* globalObject, const String& key, const BunString* typeAttribute, const CodeString* pluginContents, ResolvedSource& source)
{
    if (!pluginContents || globalObject->hasOverriddenModuleWrapper)
        return nullptr;
    auto provider = Zig::SourceProvider::create(globalObject, source, JSC::SourceProviderSourceType::Program);
    if (Bun::IsolatedModuleCache::canUse(globalObject->vm(), globalObject->bunVM(), typeAttribute))
        Bun::IsolatedModuleCache::insert(globalObject->vm(), key, provider.get(), pluginContents);
    return RefPtr<JSC::SourceProvider>(WTF::move(provider));
}

template<typename Source>
static void provideFetchForSyncRequire(Zig::GlobalObject* globalObject, const WTF::String& keyString, Source&& source)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto key = JSC::Identifier::fromString(vm, keyString);
    auto* loader = globalObject->moduleLoader();
    JSC::VM::SynchronousModuleQueue queue;
    queue.prev = vm.m_synchronousModuleQueue;
    vm.m_synchronousModuleQueue = &queue;
    if (auto* entry = loader->registryEntry(key); entry && entry->status() == JSC::ModuleRegistryEntry::Status::Fetching) {
        // An in-flight static `import` already created this entry in Fetching
        // state and piped entry->m_fetchPromise from the embedder fetch promise
        // via pipeFrom() (which sets isFirstResolvingFunctionCalled on
        // m_fetchPromise, making entry->provideFetch() a no-op). Resolve the
        // pending embedder fetch promise(s) directly so pipeFrom -> makeModule
        // -> fetchComplete -> finishLoadingImportedModule all run synchronously
        // through the loader's private queue, sharing one module record between
        // require() and the pending importer.
        JSC::JSSourceCode* jsSourceCode = nullptr;
        if constexpr (std::is_same_v<std::decay_t<Source>, JSC::JSSourceCode*>) {
            jsSourceCode = source;
        } else {
            jsSourceCode = JSC::JSSourceCode::create(vm, std::forward<Source>(source));
        }
        auto pending = takePendingAsyncFetches(globalObject, keyString);
        bool resolvedPending = false;
        for (auto* pendingPromise : pending) {
            if (pendingPromise->status() == JSC::JSPromise::Status::Pending) {
                pendingPromise->resolve(globalObject, vm, jsSourceCode);
                resolvedPending = true;
                if (scope.exception()) {
                    vm.m_synchronousModuleQueue = queue.prev;
                    return;
                }
            }
        }
        if (!resolvedPending) {
            entry->provideFetch(globalObject, jsSourceCode);
        }
    } else {
        loader->provideFetch(globalObject, key, JSC::ScriptFetchParameters::Type::JavaScript, std::forward<Source>(source));
    }
    if (!scope.exception())
        JSC::JSModuleLoader::drainSynchronousModuleQueue(globalObject);
    vm.m_synchronousModuleQueue = queue.prev;
}

static JSValue requireFromIsolatedModuleCache(Zig::GlobalObject* globalObject, JSCommonJSModule* target, const String& key, const BunString* typeAttribute, const CodeString* pluginContents)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (!Bun::IsolatedModuleCache::canUse(vm, globalObject->bunVM(), typeAttribute))
        return {};
    auto* cached = Bun::IsolatedModuleCache::lookup(vm, key, pluginContents);
    if (!cached)
        return {};
    if (cached->sourceType() == JSC::SourceProviderSourceType::Program) {
        // The wrapper override only affects CJS evaluation; if it's
        // active, re-transpile so the override can run.
        if (globalObject->hasOverriddenModuleWrapper)
            return {};
        target->evaluate(globalObject, Ref(*cached), cached->m_resolvedSource.tag == ResolvedSourceTagPackageJSONTypeModule);
        RETURN_IF_EXCEPTION(scope, {});
        return target;
    }
    provideFetchForSyncRequire(globalObject, key, JSC::SourceCode(Ref(*cached)));
    RETURN_IF_EXCEPTION(scope, {});
    return jsNumber(-1);
}

JSValue fetchCommonJSModule(
    Zig::GlobalObject* globalObject,
    JSCommonJSModule* target,
    JSValue specifierValue,
    String specifierWtfString,
    BunString* referrer,
    BunString* typeAttribute)
{
    void* bunVM = globalObject->bunVM();
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    ErrorableResolvedSource resValue;
    resValue.success = false;
    memset(&resValue.result, 0, sizeof resValue.result);

    ErrorableResolvedSource* res = &resValue;
    ResolvedSourceCodeHolder sourceCodeHolder(res);

#if ENABLE(AOT)
    if (Bun::hasCompiledModules()) [[unlikely]] {
        String requesterPath = Bun::requesterForRequire(target, referrer ? referrer->toWTFString(BunString::ZeroCopy) : String());
        JSC::AOT::ModuleRequesterScope requesterScope(globalObject, requesterPath);
        bool hasRun = Bun::requireCompiledModule(globalObject, target, specifierWtfString, !!typeAttribute);
        RETURN_IF_EXCEPTION(scope, {});
        if (hasRun)
            RELEASE_AND_RETURN(scope, target);
    }
#endif

    BunString specifier = Bun::toString(specifierWtfString);

    bool wasModuleMock = false;

    // When "bun test" is enabled, allow users to override builtin modules
    // This is important for being able to trivially mock things like the filesystem.
    if (isBunTest) {
        Zig::BunPlugin::OnLoad::Matches onLoadMatches;
        JSC::JSValue virtualModuleResult = Bun::runVirtualModule(globalObject, &specifier, wasModuleMock, onLoadMatches);
        RETURN_IF_EXCEPTION(scope, {});
        if (virtualModuleResult) {
            JSValue promiseOrCommonJSModule = handleVirtualModuleResult<true>(globalObject, virtualModuleResult, res, &specifier, referrer, wasModuleMock, target, specifierValue.isString() ? JSC::asString(specifierValue) : nullptr, typeAttribute);
            RETURN_IF_EXCEPTION(scope, {});

            // If we assigned module.exports to the virtual module, we're done here.
            if (promiseOrCommonJSModule == target || promiseOrCommonJSModule.isNumber()) {
                RELEASE_AND_RETURN(scope, promiseOrCommonJSModule);
            }
            JSPromise* promise = uncheckedDowncast<JSPromise>(promiseOrCommonJSModule);
            switch (promise->status()) {
            case JSPromise::Status::Rejected: {
                promise->markAsHandled();
                JSC::throwException(globalObject, scope, promise->result());
                RELEASE_AND_RETURN(scope, JSValue {});
            }
            case JSPromise::Status::Pending: {
                auto* error = createTypeError(globalObject, makeString("require() async module \""_s, specifierWtfString, "\" is unsupported. use \"await import()\" instead."_s));
                error->putDirect(vm, JSC::Identifier::fromString(vm, "code"_s), JSC::jsString(vm, WTF::String("ERR_REQUIRE_ASYNC_MODULE"_s)), 0);
                JSC::throwException(globalObject, scope, error);
                RELEASE_AND_RETURN(scope, JSValue {});
            }
            case JSPromise::Status::Fulfilled: {
                if (!res->success) {
                    throwException(scope, res->result.err, globalObject);
                    RELEASE_AND_RETURN(scope, {});
                }
                if (!wasModuleMock) {
                    auto* jsSourceCode = uncheckedDowncast<JSSourceCode>(promise->result());
                    provideFetchForSyncRequire(globalObject, specifierWtfString, jsSourceCode);
                    RETURN_IF_EXCEPTION(scope, {});
                }
                RELEASE_AND_RETURN(scope, jsNumber(-1));
            }
            }
        }
    }

    auto builtin = fetchBuiltinModuleWithoutResolution(globalObject, &specifier, res);
    RETURN_IF_EXCEPTION(scope, {});
    if (builtin) {
        if (!res->success) {
            // A file embedded in a standalone executable is served by the builtin probe.
            // A CommonJS one is evaluated right here like any require()d CJS file (the
            // module loader path would find `target` already in the require map and
            // never give it its source); only ES modules go through the loader.
            if (res->result.value.isCommonJSModule) {
                res->success = true;
                target->evaluate(globalObject, specifierWtfString, res->result.value);
                RETURN_IF_EXCEPTION(scope, {});
                RELEASE_AND_RETURN(scope, target);
            }
            RELEASE_AND_RETURN(scope, builtin);
        }
        target->setExportsObject(builtin);
        target->hasEvaluated = true;
        RELEASE_AND_RETURN(scope, target);
    }

    // When "bun test" is NOT enabled, disable users from overriding builtin modules
    if (!isBunTest) {
        if (hasAlreadyLoadedESMVersionSoWeShouldntTranspileItTwice(vm, globalObject, specifierWtfString)) {
            RELEASE_AND_RETURN(scope, jsNumber(-1));
        }
        Zig::BunPlugin::OnLoad::Matches onLoadMatches;
        JSC::JSValue virtualModuleResult = Bun::runVirtualModule(globalObject, &specifier, wasModuleMock, onLoadMatches);
        RETURN_IF_EXCEPTION(scope, {});
        if (virtualModuleResult) {
            JSValue promiseOrCommonJSModule = handleVirtualModuleResult<true>(globalObject, virtualModuleResult, res, &specifier, referrer, wasModuleMock, target, specifierValue.isString() ? JSC::asString(specifierValue) : nullptr, typeAttribute);
            RETURN_IF_EXCEPTION(scope, {});

            // If we assigned module.exports to the virtual module, we're done here.
            if (promiseOrCommonJSModule == target || promiseOrCommonJSModule.isNumber()) {
                RELEASE_AND_RETURN(scope, promiseOrCommonJSModule);
            }
            JSPromise* promise = uncheckedDowncast<JSPromise>(promiseOrCommonJSModule);
            switch (promise->status()) {
            case JSPromise::Status::Rejected: {
                promise->markAsHandled();
                JSC::throwException(globalObject, scope, promise->result());
                RELEASE_AND_RETURN(scope, JSValue {});
            }
            case JSPromise::Status::Pending: {
                auto* error = createTypeError(globalObject, makeString("require() async module \""_s, specifierWtfString, "\" is unsupported. use \"await import()\" instead."_s));
                error->putDirect(vm, JSC::Identifier::fromString(vm, "code"_s), JSC::jsString(vm, WTF::String("ERR_REQUIRE_ASYNC_MODULE"_s)), 0);
                JSC::throwException(globalObject, scope, error);
                RELEASE_AND_RETURN(scope, JSValue {});
            }
            case JSPromise::Status::Fulfilled: {
                if (!res->success) {
                    throwException(scope, res->result.err, globalObject);
                    RELEASE_AND_RETURN(scope, {});
                }
                if (!wasModuleMock) {
                    auto* jsSourceCode = uncheckedDowncast<JSSourceCode>(promise->result());
                    provideFetchForSyncRequire(globalObject, specifierWtfString, jsSourceCode);
                    RETURN_IF_EXCEPTION(scope, {});
                }
                RELEASE_AND_RETURN(scope, jsNumber(-1));
            }
            }
        }
    }

    if (hasAlreadyLoadedESMVersionSoWeShouldntTranspileItTwice(vm, globalObject, specifierWtfString)) {
        RELEASE_AND_RETURN(scope, jsNumber(-1));
    }

    JSValue cached = requireFromIsolatedModuleCache(globalObject, target, specifierWtfString, typeAttribute, nullptr);
    RETURN_IF_EXCEPTION(scope, {});
    if (cached)
        return cached;

    return fetchCommonJSModuleNonBuiltin<false>(bunVM, vm, globalObject, &specifier, specifierValue, referrer, typeAttribute, res, target, specifierWtfString, BunLoaderTypeNone, scope);
}

template<bool isExtension>
JSValue fetchCommonJSModuleNonBuiltin(
    void* bunVM,
    JSC::VM& vm,
    Zig::GlobalObject* globalObject,
    BunString* specifier,
    JSC::JSValue specifierValue,
    BunString* referrer,
    BunString* typeAttribute,
    ErrorableResolvedSource* res,
    JSCommonJSModule* target,
    String specifierWtfString,
    BunLoaderType forceLoaderType,
    JSC::ThrowScope& scope,
    const CodeString* pluginContents)
{
    if (pluginContents) {
        // The engine refuses what it parses as JavaScript. With a loader of data, the text becomes a module without that.
        THROW_AND_RETURN_IF_CODE_GENERATION_FROM_STRINGS_IS_STRICT(globalObject, scope, {});
        if (hasAlreadyLoadedESMVersionSoWeShouldntTranspileItTwice(vm, globalObject, specifierWtfString))
            RELEASE_AND_RETURN(scope, jsNumber(-1));
        JSValue cached = requireFromIsolatedModuleCache(globalObject, target, specifierWtfString, typeAttribute, pluginContents);
        RETURN_IF_EXCEPTION(scope, {});
        if (cached)
            return cached;
        Bun__transpileVirtualModule(globalObject, specifier, referrer, const_cast<ZigString*>(&pluginContents->string), pluginContents->loader, res);
    } else {
        Bun__transpileFile(bunVM, globalObject, specifier, referrer, typeAttribute, res, false, !isExtension, forceLoaderType);
    }
    if (res->success && res->result.value.isCommonJSModule) {
        if constexpr (isExtension) {
            target->evaluateWithPotentiallyOverriddenCompile(globalObject, specifierWtfString, specifierValue, res->result.value);
        } else if (auto provider = commonJSProviderOfPluginContents(globalObject, specifierWtfString, typeAttribute, pluginContents, res->result.value)) {
            target->evaluate(globalObject, provider.releaseNonNull(), res->result.value.tag == ResolvedSourceTagPackageJSONTypeModule);
        } else {
            target->evaluate(globalObject, specifierWtfString, res->result.value);
        }
        RETURN_IF_EXCEPTION(scope, {});
        RELEASE_AND_RETURN(scope, target);
    }

    if (!res->success) {
        throwException(scope, res->result.err, globalObject);
        RELEASE_AND_RETURN(scope, {});
    }

    // The JSONForObjectLoader tag is source code returned from Bun that needs
    // to go through the JSON parser in JSC.
    //
    // We don't use JSON.parse directly in JS because we want the top-level keys of the JSON
    // object to be accessible as named imports.
    //
    // We don't use Bun's JSON parser because JSON.parse is faster and
    // handles stack overflow better.
    //
    // When parsing tsconfig.*.json or jsconfig.*.json, we go through Bun's JSON
    // parser instead to support comments and trailing commas.
    if (res->result.value.tag == SyntheticModuleType::JSONForObjectLoader) {
        WTF::String jsonSource = res->result.value.source_code.toWTFString(BunString::NonNull);
        JSC::JSValue value = JSC::JSONParseWithException(globalObject, jsonSource);
        RETURN_IF_EXCEPTION(scope, {});

        target->putDirect(vm, WebCore::clientData(vm)->builtinNames().exportsPublicName(), value, 0);
        if (typeAttribute && !typeAttribute->isEmpty())
            target->loadedWithTypeAttribute = true;
        target->hasEvaluated = true;
        RELEASE_AND_RETURN(scope, target);

    }
    // TOML and JSONC may go through here
    else if (res->result.value.tag == SyntheticModuleType::ExportsObject || res->result.value.tag == SyntheticModuleType::ExportDefaultObject) {
        JSC::JSValue value = JSC::JSValue::decode(res->result.value.jsvalue_for_export);
        if (!value) {
            JSC::throwException(globalObject, scope, JSC::createSyntaxError(globalObject, "Failed to parse Object"_s));
            RELEASE_AND_RETURN(scope, {});
        }

        target->putDirect(vm, WebCore::clientData(vm)->builtinNames().exportsPublicName(), value, 0);
        if (typeAttribute && !typeAttribute->isEmpty())
            target->loadedWithTypeAttribute = true;
        target->hasEvaluated = true;
        RELEASE_AND_RETURN(scope, target);
    } else if (res->result.value.tag == SyntheticModuleType::CommonJSCustomExtension) {
        if constexpr (isExtension) {
            ASSERT_NOT_REACHED();
            JSC::throwException(globalObject, scope, JSC::createSyntaxError(globalObject, "Recursive extension. This is a bug in Bun"_s));
            RELEASE_AND_RETURN(scope, {});
        }
        evaluateCommonJSCustomExtension(globalObject, target, specifierWtfString, specifierValue, JSC::JSValue::decode(res->result.value.cjsCustomExtension));
        RETURN_IF_EXCEPTION(scope, {});
        RELEASE_AND_RETURN(scope, target);
    }

    auto&& provider = Zig::SourceProvider::create(globalObject, res->result.value);
    if (Bun::IsolatedModuleCache::canUse(vm, bunVM, typeAttribute))
        Bun::IsolatedModuleCache::insertIfAbsent(vm, specifierWtfString, provider.get(), pluginContents);
    // provideFetch() now drives the C++ loader pipeline (parse -> module record)
    // via internal microtasks. We're about to hand this entry to require(esm)'s
    // synchronous load path, so run those reactions through the loader's
    // private queue instead of leaving them on the user microtask queue we're
    // currently inside of.
    provideFetchForSyncRequire(globalObject, specifierWtfString, JSC::SourceCode(provider));
    RETURN_IF_EXCEPTION(scope, {});
    RELEASE_AND_RETURN(scope, jsNumber(-1));
}

// Explicit instantiations of fetchCommonJSModuleNonBuiltin
template JSValue fetchCommonJSModuleNonBuiltin<true>(
    void* bunVM,
    JSC::VM& vm,
    Zig::GlobalObject* globalObject,
    BunString* specifier,
    JSC::JSValue specifierValue,
    BunString* referrer,
    BunString* typeAttribute,
    ErrorableResolvedSource* res,
    JSCommonJSModule* target,
    String specifierWtfString,
    BunLoaderType forceLoaderType,
    JSC::ThrowScope& scope,
    const CodeString* pluginContents);
template JSValue fetchCommonJSModuleNonBuiltin<false>(
    void* bunVM,
    JSC::VM& vm,
    Zig::GlobalObject* globalObject,
    BunString* specifier,
    JSC::JSValue specifierValue,
    BunString* referrer,
    BunString* typeAttribute,
    ErrorableResolvedSource* res,
    JSCommonJSModule* target,
    String specifierWtfString,
    BunLoaderType forceLoaderType,
    JSC::ThrowScope& scope,
    const CodeString* pluginContents);

extern "C" bool isBunTest;

template<bool allowPromise>
static JSValue fetchESMSourceCode(
    Zig::GlobalObject* globalObject,
    JSC::JSString* specifierJS,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer,
    BunString* typeAttribute,
    const CodeString* pluginContents)
{
    void* bunVM = globalObject->bunVM();
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    ResolvedSourceCodeHolder sourceCodeHolder(res);

    const auto reject = [&](JSC::JSValue exception) -> JSValue {
        if constexpr (allowPromise) {
            RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
        } else {
            throwException(globalObject, scope, exception);
            return {};
        }
    };

    const auto rejectOrResolve = [&](JSValue code) -> JSValue {
        if (auto* exception = scope.exception()) {
            if constexpr (!allowPromise) {
                scope.release();
                return {};
            }

            (void)scope.tryClearException();
            RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
        }

        res->success = true;

        if constexpr (allowPromise) {
            auto* ret = resolvedInternalPromise(globalObject, code);
            scope.release();
            return ret;
        } else {
            return code;
        }
    };

    bool wasModuleMock = false;

    // When "bun test" is enabled, allow users to override builtin modules
    // This is important for being able to trivially mock things like the filesystem.
    if (isBunTest && !pluginContents) {
        Zig::BunPlugin::OnLoad::Matches onLoadMatches;
        JSC::JSValue virtualModuleResult = Bun::runVirtualModule(globalObject, specifier, wasModuleMock, onLoadMatches);
        RETURN_IF_EXCEPTION(scope, {});
        if (virtualModuleResult) {
            RELEASE_AND_RETURN(scope, handleVirtualModuleResult<allowPromise>(globalObject, virtualModuleResult, res, specifier, referrer, wasModuleMock, nullptr, specifierJS, typeAttribute));
        }
    }

    if (!pluginContents && Bun__fetchBuiltinModule(bunVM, globalObject, specifier, referrer, res)) {
        if (!res->success) {
            throwException(scope, res->result.err, globalObject);
            auto* exception = scope.exception();
            (void)scope.tryClearException();
            RELEASE_AND_RETURN(scope, reject(exception));
        }

        // This can happen if it's a `bun build --compile`'d CommonJS file
        if (res->result.value.isCommonJSModule) {
            auto created = Bun::createCommonJSModule(globalObject, specifierJS, res->result.value);
            EXCEPTION_ASSERT(created.has_value() == !scope.exception());
            if (created.has_value()) {
                RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(created.value()))));
            }

            if constexpr (allowPromise) {
                auto* exception = scope.exception();
                (void)scope.tryClearException();
                RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
            } else {
                scope.release();
                return {};
            }
        }

        auto moduleKey = specifier->toWTFString(BunString::ZeroCopy);

        // bun:wrap and a few other builtins return real JS source (not a
        // synthetic generator). Their providers are identical across globals,
        // so check the isolation cache before re-creating one.
        const bool useIsolationCacheForBuiltin = Bun::IsolatedModuleCache::canUse(vm, bunVM, typeAttribute);
        if (useIsolationCacheForBuiltin) {
            if (auto* cached = Bun::IsolatedModuleCache::lookup(vm, moduleKey)) {
                RELEASE_AND_RETURN(scope, rejectOrResolve(JSC::JSSourceCode::create(vm, JSC::SourceCode(Ref(*cached)))));
            }
        }

        auto tag = res->result.value.tag;
        switch (tag) {
        case SyntheticModuleType::ESM: {
            auto&& provider = Zig::SourceProvider::create(globalObject, res->result.value, JSC::SourceProviderSourceType::Module, true);
            if (useIsolationCacheForBuiltin)
                Bun::IsolatedModuleCache::insert(vm, moduleKey, provider.get());
            RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, JSC::SourceCode(provider))));
        }

#define CASE(str, name)                                                                                                                              \
    case (SyntheticModuleType::name): {                                                                                                              \
        auto source = JSC::SourceCode(JSC::SyntheticSourceProvider::create(generateNativeModule_##name, JSC::SourceOrigin(), WTF::move(moduleKey))); \
        RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(source))));                                                     \
    }
            BUN_FOREACH_ESM_NATIVE_MODULE(CASE)
#undef CASE

#define LAZY_CASE(str, name)                                                                                                                                        \
    case (SyntheticModuleType::name): {                                                                                                                             \
        auto source = JSC::SourceCode(JSC::SyntheticSourceProvider::createWithLazyExports(generateNativeModule_##name, JSC::SourceOrigin(), WTF::move(moduleKey))); \
        RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(source))));                                                                    \
    }
            BUN_FOREACH_LAZY_ESM_NATIVE_MODULE(LAZY_CASE)
#undef LAZY_CASE

        // CommonJS modules from src/js/*
        default: {
            if (tag & SyntheticModuleType::InternalModuleRegistryFlag) {
                constexpr auto mask = (SyntheticModuleType::InternalModuleRegistryFlag - 1);
                auto source = JSC::SourceCode(JSC::SyntheticSourceProvider::create(generateInternalModuleSourceCode(globalObject, static_cast<InternalModuleRegistry::Field>(tag & mask)), JSC::SourceOrigin(URL(makeString("builtins://"_s, moduleKey))), moduleKey));
                RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(source))));
            } else {
                auto&& provider = Zig::SourceProvider::create(globalObject, res->result.value, JSC::SourceProviderSourceType::Module, true);
                if (useIsolationCacheForBuiltin)
                    Bun::IsolatedModuleCache::insert(vm, moduleKey, provider.get());
                RELEASE_AND_RETURN(scope, rejectOrResolve(JSC::JSSourceCode::create(vm, JSC::SourceCode(provider))));
            }
        }
        }
    }

    // When "bun test" is NOT enabled, disable users from overriding builtin modules
    if (!isBunTest && !pluginContents) {
        Zig::BunPlugin::OnLoad::Matches onLoadMatches;
        JSC::JSValue virtualModuleResult = Bun::runVirtualModule(globalObject, specifier, wasModuleMock, onLoadMatches);
        RETURN_IF_EXCEPTION(scope, {});
        if (virtualModuleResult) {
            RELEASE_AND_RETURN(scope, handleVirtualModuleResult<allowPromise>(globalObject, virtualModuleResult, res, specifier, referrer, wasModuleMock, nullptr, specifierJS, typeAttribute));
        }
    }

    const bool useIsolationCache = Bun::IsolatedModuleCache::canUse(vm, bunVM, typeAttribute);
    if (useIsolationCache) {
        if (auto* cached = Bun::IsolatedModuleCache::lookup(vm, specifier->toWTFString(BunString::ZeroCopy), pluginContents)) {
            res->success = true;
            if (cached->sourceType() != JSC::SourceProviderSourceType::Program) {
                RELEASE_AND_RETURN(scope, rejectOrResolve(JSC::JSSourceCode::create(vm, JSC::SourceCode(Ref(*cached)))));
            }
            // Mirror the guard in fetchCommonJSModule: a Module.wrap override only
            // affects CJS evaluation, so don't serve a cached Program-type provider
            // when one is active in this global — fall through to re-transpile.
            if (!globalObject->hasOverriddenModuleWrapper) {
                auto created = Bun::createCommonJSModule(globalObject, specifierJS, Ref(*cached), cached->m_resolvedSource.tag == ResolvedSourceTagPackageJSONTypeModule);
                EXCEPTION_ASSERT(created.has_value() == !scope.exception());
                if (created.has_value()) {
                    RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(created.value()))));
                }
                if constexpr (allowPromise) {
                    auto* exception = scope.exception();
                    (void)scope.tryClearException();
                    RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
                } else {
                    scope.release();
                    return {};
                }
            }
        }
    }

    if (pluginContents) {
        // As in fetchCommonJSModuleNonBuiltin.
        if (Bun::isCodeGenerationFromStringsStrict()) [[unlikely]]
            RELEASE_AND_RETURN(scope, reject(Bun::createCodeGenerationFromStringsError(globalObject)));
        Bun__transpileVirtualModule(globalObject, specifier, referrer, const_cast<ZigString*>(&pluginContents->string), pluginContents->loader, res);
    } else if constexpr (allowPromise) {
        auto* pendingCtx = Bun__transpileFile(bunVM, globalObject, specifier, referrer, typeAttribute, res, true, false, BunLoaderTypeNone);
        if (pendingCtx) {
            registerPendingAsyncFetch(globalObject, specifier->toWTFString(BunString::ZeroCopy), pendingCtx);
            return pendingCtx;
        }
    } else {
        Bun__transpileFile(bunVM, globalObject, specifier, referrer, typeAttribute, res, false, false, BunLoaderTypeNone);
    }

    if (res->success && res->result.value.isCommonJSModule) {
        auto provider = commonJSProviderOfPluginContents(globalObject, specifier->toWTFString(BunString::ZeroCopy), typeAttribute, pluginContents, res->result.value);
        auto created = provider
            ? Bun::createCommonJSModule(globalObject, specifierJS, provider.releaseNonNull(), res->result.value.tag == ResolvedSourceTagPackageJSONTypeModule)
            : Bun::createCommonJSModule(globalObject, specifierJS, res->result.value);
        EXCEPTION_ASSERT(created.has_value() == !scope.exception());
        if (created.has_value()) {
            RELEASE_AND_RETURN(scope, rejectOrResolve(JSSourceCode::create(vm, WTF::move(created.value()))));
        }

        if constexpr (allowPromise) {
            auto* exception = scope.exception();
            (void)scope.tryClearException();
            RELEASE_AND_RETURN(scope, rejectedInternalPromise(globalObject, exception));
        } else {
            scope.release();
            return {};
        }
    }

    if (!res->success) {
        throwException(scope, res->result.err, globalObject);
        auto* exception = scope.exception();
        (void)scope.tryClearException();
        RELEASE_AND_RETURN(scope, reject(exception));
    }

    // The JSONForObjectLoader tag is source code returned from Bun that needs
    // to go through the JSON parser in JSC.
    //
    // We don't use JSON.parse directly in JS because we want the top-level keys of the JSON
    // object to be accessible as named imports.
    //
    // We don't use Bun's JSON parser because JSON.parse is faster and
    // handles stack overflow better.
    //
    // When parsing tsconfig.*.json or jsconfig.*.json, we go through Bun's JSON
    // parser instead to support comments and trailing commas.
    if (res->result.value.tag == SyntheticModuleType::JSONForObjectLoader) {
        WTF::String jsonSource = res->result.value.source_code.toWTFString(BunString::NonNull);
        JSC::JSValue value = JSC::JSONParseWithException(globalObject, jsonSource);
        if (scope.exception()) [[unlikely]] {
            auto* exception = scope.exception();
            (void)scope.tryClearException();
            RELEASE_AND_RETURN(scope, reject(exception));
        }

        // JSON can become strings, null, numbers, booleans so we must handle "export default 123"
        RELEASE_AND_RETURN(scope, rejectOrResolve(createJSValueModuleSourceCode(vm, value, specifier->toWTFString(BunString::ZeroCopy))));
    }
    // TOML and JSONC may go through here
    else if (res->result.value.tag == SyntheticModuleType::ExportsObject) {
        JSC::JSValue value = JSC::JSValue::decode(res->result.value.jsvalue_for_export);
        if (!value) {
            RELEASE_AND_RETURN(scope, reject(JSC::createSyntaxError(globalObject, "Failed to parse Object"_s)));
        }

        // JSON can become strings, null, numbers, booleans so we must handle "export default 123"
        RELEASE_AND_RETURN(scope, rejectOrResolve(createJSValueModuleSourceCode(vm, value, specifier->toWTFString(BunString::ZeroCopy))));
    } else if (res->result.value.tag == SyntheticModuleType::ExportDefaultObject) {
        JSC::JSValue value = JSC::JSValue::decode(res->result.value.jsvalue_for_export);
        if (!value) {
            RELEASE_AND_RETURN(scope, reject(JSC::createSyntaxError(globalObject, "Failed to parse Object"_s)));
        }

        // JSON can become strings, null, numbers, booleans so we must handle "export default 123"
        RELEASE_AND_RETURN(scope, rejectOrResolve(createJSValueExportDefaultObjectSourceCode(vm, value, specifier->toWTFString(BunString::ZeroCopy))));
    }

    auto provider = Zig::SourceProvider::create(globalObject, res->result.value);
    if (useIsolationCache) {
        Bun::IsolatedModuleCache::insert(vm, specifier->toWTFString(BunString::ZeroCopy), provider.get(), pluginContents);
    }
    RELEASE_AND_RETURN(scope, rejectOrResolve(JSC::JSSourceCode::create(vm, JSC::SourceCode(WTF::move(provider)))));
}

JSValue fetchESMSourceCodeSync(
    Zig::GlobalObject* globalObject,
    JSC::JSString* specifierJS,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer,
    BunString* typeAttribute)
{
    return fetchESMSourceCode<false>(globalObject, specifierJS, res, specifier, referrer, typeAttribute);
}

JSValue fetchESMSourceCodeAsync(
    Zig::GlobalObject* globalObject,
    JSC::JSString* specifierJS,
    ErrorableResolvedSource* res,
    BunString* specifier,
    BunString* referrer,
    BunString* typeAttribute)
{
    return fetchESMSourceCode<true>(globalObject, specifierJS, res, specifier, referrer, typeAttribute);
}

JSC::JSObject* appendNativeModuleExports(Zig::GlobalObject* globalObject, uint32_t registryID, Vector<JSC::Identifier, 4>& exportNames, JSC::MarkedArgumentBuffer& exportValues)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    const JSC::Identifier& moduleKey = vm.propertyNames->emptyIdentifier;
    JSC::JSObject* deferredExportsSource = nullptr;

    switch (SyntheticModuleType::InternalModuleRegistryFlag | registryID) {
#define CASE(str, name)                                                                  \
    case SyntheticModuleType::name:                                                      \
        generateNativeModule_##name(globalObject, moduleKey, exportNames, exportValues); \
        break;
        BUN_FOREACH_ESM_NATIVE_MODULE(CASE)
#undef CASE

#define LAZY_CASE(str, name)                                                                                     \
    case SyntheticModuleType::name:                                                                              \
        deferredExportsSource = generateNativeModule_##name(globalObject, moduleKey, exportNames, exportValues); \
        break;
        BUN_FOREACH_LAZY_ESM_NATIVE_MODULE(LAZY_CASE)
#undef LAZY_CASE

    default:
        RELEASE_ASSERT_NOT_REACHED();
    }
    RETURN_IF_EXCEPTION(scope, nullptr);

    return deferredExportsSource;
}
}

using namespace Bun;

BUN_DEFINE_HOST_FUNCTION(jsFunctionEvictIsolationSourceProviderCache, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSValue arg = callFrame->argument(0);
    if (arg.isUndefined()) {
        Bun::IsolatedModuleCache::clear(vm);
        return JSC::JSValue::encode(JSC::jsUndefined());
    }
    if (auto* str = arg.toStringOrNull(globalObject))
        Bun::IsolatedModuleCache::evict(vm, str->value(globalObject));
    return JSC::JSValue::encode(JSC::jsUndefined());
}

BUN_DEFINE_HOST_FUNCTION(jsFunctionOnLoadObjectResultResolve, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    ErrorableResolvedSource res;
    res.success = false;
    memset(&res.result, 0, sizeof res.result);
    JSC::JSValue objectResult = callFrame->argument(0);
    PendingVirtualModuleResult* pendingModule = uncheckedDowncast<PendingVirtualModuleResult>(callFrame->argument(1));
    JSC::JSValue specifierString = pendingModule->internalField(0).get();
    JSC::JSValue referrerString = pendingModule->internalField(1).get();
    pendingModule->internalField(0).set(vm, pendingModule, JSC::jsUndefined());
    pendingModule->internalField(1).set(vm, pendingModule, JSC::jsUndefined());
    JSC::JSPromise* promise = pendingModule->internalPromise();

    BunString specifier = Bun::toString(globalObject, specifierString);
    BunString referrer = Bun::toString(globalObject, referrerString);
    auto scope = DECLARE_THROW_SCOPE(vm);

    bool wasModuleMock = pendingModule->wasModuleMock;
    JSC::JSValue moduleMock = pendingModule->internalField(PendingVirtualModuleResult::ModuleMock).get();
    pendingModule->internalField(PendingVirtualModuleResult::ModuleMock).set(vm, pendingModule, JSC::jsUndefined());
    if (wasModuleMock && moduleMock && moduleMock.isObject()) {
        objectResult = moduleMock;
    }

    JSC::JSValue result = handleVirtualModuleResult<false>(static_cast<Zig::GlobalObject*>(globalObject), objectResult, &res, &specifier, &referrer, wasModuleMock, nullptr, specifierString.isString() ? JSC::asString(specifierString) : nullptr);
    if (!scope.exception() && !res.success) [[unlikely]] {
        throwException(globalObject, scope, result);
    }
    if (scope.exception()) [[unlikely]] {
        promise->markAsHandled();
        auto retValue = JSValue::encode(promise->rejectWithCaughtException(vm, scope));
        pendingModule->internalField(2).set(vm, pendingModule, JSC::jsUndefined());
        return retValue;
    }
    scope.release();
    promise->resolve(globalObject, vm, result);
    pendingModule->internalField(2).set(vm, pendingModule, JSC::jsUndefined());
    return JSValue::encode(jsUndefined());
}

BUN_DEFINE_HOST_FUNCTION(jsFunctionOnLoadObjectResultReject, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSValue reason = callFrame->argument(0);
    PendingVirtualModuleResult* pendingModule = uncheckedDowncast<PendingVirtualModuleResult>(callFrame->argument(1));
    pendingModule->internalField(0).set(vm, pendingModule, JSC::jsUndefined());
    pendingModule->internalField(1).set(vm, pendingModule, JSC::jsUndefined());
    JSC::JSPromise* promise = pendingModule->internalPromise();

    pendingModule->internalField(2).set(vm, pendingModule, JSC::jsUndefined());
    promise->markAsHandled();
    promise->reject(vm, reason);

    return JSValue::encode(reason);
}
