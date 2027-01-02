#include "root.h"
#include <JavaScriptCore/FunctionPrototype.h>
#include "ModuleGraph.h"

#include "BunClientData.h"
#include "ErrorCode.h"
#include "ZigGlobalObject.h"

#include <JavaScriptCore/CallData.h>
#include <JavaScriptCore/CodeBlock.h>
#include <JavaScriptCore/IdentifierInlines.h>
#include <JavaScriptCore/InternalFieldTuple.h>
#include <JavaScriptCore/JSCInlines.h>
#include <JavaScriptCore/JSCast.h>
#include <JavaScriptCore/JSLexicalEnvironment.h>
#include <JavaScriptCore/JSMap.h>
#include <JavaScriptCore/JSMapInlines.h>
#include <JavaScriptCore/JSModuleLoader.h>
#include <JavaScriptCore/JSObject.h>
#include <JavaScriptCore/JSPromise.h>
#include <JavaScriptCore/JSString.h>
#include <JavaScriptCore/ModuleProgramExecutable.h>
#include <JavaScriptCore/ObjectConstructor.h>
#include <JavaScriptCore/PropertyNameArray.h>
#include <JavaScriptCore/SourceOrigin.h>
#include <JavaScriptCore/SymbolTable.h>
#include <wtf/text/StringBuilder.h>

namespace Bun {

using namespace JSC;

static constexpr auto s_moduleGraphFrameKey = "__bun_module_graph__"_s;

static ModuleGraphState& ensureModuleGraphState(Zig::GlobalObject* globalObject)
{
    if (!globalObject->m_moduleGraphs) {
        globalObject->m_moduleGraphs = makeUnique<ModuleGraphState>(globalObject->vm());
    }
    return *globalObject->m_moduleGraphs;
}

static JSValue currentAsyncContext(Zig::GlobalObject* globalObject)
{
    if (auto* data = globalObject->m_asyncContextData.get()) {
        JSValue val = data->getInternalField(0);
        return val.isEmpty() ? jsUndefined() : val;
    }
    return jsUndefined();
}

static void setCurrentAsyncContext(Zig::GlobalObject* globalObject, JSValue value)
{
    if (auto* data = globalObject->m_asyncContextData.get()) {
        data->putInternalField(globalObject->vm(), 0, value.isEmpty() ? jsUndefined() : value);
    }
}

static JSObject* findModuleGraphFrameInContext(VM& vm, JSValue asyncContext, Zig::GlobalObject* realmGlobal = nullptr)
{
    JSValue cur = asyncContext;
    while (cur.isObject()) {
        JSObject* frame = cur.getObject();
        Identifier storageIdent = Identifier::fromString(vm, "storage"_s);
        PropertySlot storageSlot(frame, PropertySlot::InternalMethodType::Get);
        if (JSObject::getOwnPropertySlot(frame, frame->globalObject(), storageIdent, storageSlot)) {
            JSValue storageVal = storageSlot.getValue(frame->globalObject(), storageIdent);
            if (storageVal && storageVal.isObject()) {
                JSObject* storageObj = storageVal.getObject();
                if (realmGlobal && storageObj == realmGlobal) {
                    return nullptr;
                }
                if (dynamicDowncast<JSModuleGraph>(storageObj)) {
                    return frame;
                }
            }
        }
        Identifier prevIdent = Identifier::fromString(vm, "prev"_s);
        PropertySlot prevSlot(frame, PropertySlot::InternalMethodType::Get);
        if (!JSObject::getOwnPropertySlot(frame, frame->globalObject(), prevIdent, prevSlot)) {
            break;
        }
        cur = prevSlot.getValue(frame->globalObject(), prevIdent);
    }
    return nullptr;
}

static JSModuleGraph* graphFromFrame(VM& vm, JSObject* frame)
{
    if (!frame) return nullptr;
    JSValue storageVal = frame->getDirect(vm, Identifier::fromString(vm, "storage"_s));
    if (storageVal && storageVal.isObject()) {
        return dynamicDowncast<JSModuleGraph>(storageVal.getObject());
    }
    return nullptr;
}

static JSModuleGraph* lookupGraphByLoader(Zig::GlobalObject* globalObject, JSModuleLoader* loader)
{
    if (!loader || loader == globalObject->moduleLoader()) {
        return nullptr;
    }
    if (!globalObject->m_moduleGraphs) {
        return nullptr;
    }
    if (auto* g = globalObject->m_moduleGraphs->graphsByLoader.get(loader)) {
        return g;
    }
    if (auto* tf = globalObject->m_moduleGraphs->testFile.get()) {
        if (tf->loader() == loader) {
            return tf;
        }
    }
    for (auto& g : globalObject->m_moduleGraphs->finishedTestFiles) {
        if (g && g->loader() == loader) {
            return g.get();
        }
    }
    return nullptr;
}

const ClassInfo JSModuleGraph::s_info = {
    "ModuleGraph"_s,
    &Base::s_info,
    nullptr,
    nullptr,
    CREATE_METHOD_TABLE(JSModuleGraph)
};

JSModuleGraph::JSModuleGraph(
    VM& vm,
    Structure* structure,
    Ref<WebCore::ScriptExecutionContext>&& context,
    JSModuleLoader* loader,
    unsigned overlayShape,
    JSObject* onError,
    JSModuleGraph* maker)
    : Base(vm, structure)
    , m_context(WTF::move(context))
    , m_loader(loader, WriteBarrierEarlyInit)
    , m_onError(onError, WriteBarrierEarlyInit)
    , m_maker(maker, WriteBarrierEarlyInit)
    , m_overlayShape(overlayShape)
{
}

void JSModuleGraph::finishCreation(VM& vm, JSGlobalObject* globalObject)
{
    Base::finishCreation(vm);
    m_requireMap.set(vm, this, JSMap::create(vm, globalObject->mapStructure()));
    if (auto* zigGlobal = dynamicDowncast<Zig::GlobalObject>(globalObject))
        zigGlobal->setAsyncContextTrackingEnabled(true);
}

void JSModuleGraph::destroy(JSCell* cell)
{
    auto* graph = static_cast<JSModuleGraph*>(cell);
    graph->m_context->removeFromContextsMap();
    graph->~JSModuleGraph();
}

template<typename CellType, SubspaceAccess mode>
GCClient::IsoSubspace* JSModuleGraph::subspaceFor(VM& vm)
{
    if constexpr (mode == SubspaceAccess::Concurrently)
        return nullptr;
    return WebCore::subspaceForImpl<JSModuleGraph, WebCore::UseCustomHeapCellType::Yes>(
        vm,
        [](auto& spaces) { return spaces.m_clientSubspaceForJSModuleGraph.get(); },
        [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForJSModuleGraph = std::forward<decltype(space)>(space); },
        [](auto& spaces) { return spaces.m_subspaceForJSModuleGraph.get(); },
        [](auto& spaces, auto&& space) { spaces.m_subspaceForJSModuleGraph = std::forward<decltype(space)>(space); },
        [](auto& server) -> JSC::HeapCellType& { return server.m_heapCellTypeForJSModuleGraph; });
}

template<typename Visitor>
void JSModuleGraph::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    auto* thisObject = uncheckedDowncast<JSModuleGraph>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitChildren(thisObject, visitor);
    visitor.append(thisObject->m_loader);
    visitor.append(thisObject->m_requireMap);
    visitor.append(thisObject->m_requireCache);
    visitor.append(thisObject->m_onError);
    visitor.append(thisObject->m_maker);
    visitor.append(thisObject->m_mainPath);
    Locker locker { thisObject->cellLock() };
    for (auto* cb : thisObject->m_commonJSWrappers) {
        visitor.appendUnbarriered(cb);
    }
    for (auto& pair : thisObject->m_moduleExecutables) {
        visitor.appendUnbarriered(pair.first);
    }
}

DEFINE_VISIT_CHILDREN(JSModuleGraph);

JSModuleGraph* JSModuleGraph::create(
    VM& vm,
    Zig::GlobalObject* globalObject,
    Structure* structure,
    JSModuleLoader* loader,
    unsigned overlayShape,
    JSObject* onError,
    JSModuleGraph* maker)
{
    auto context = adoptRef(*new WebCore::ScriptExecutionContext(&vm, globalObject, std::numeric_limits<int32_t>::max()));
    auto* graph = new (NotNull, allocateCell<JSModuleGraph>(vm)) JSModuleGraph(
        vm,
        structure,
        WTF::move(context),
        loader,
        overlayShape,
        onError,
        maker);
    graph->finishCreation(vm, globalObject);
    if (loader) {
        if (!globalObject->m_moduleGraphs) {
            globalObject->m_moduleGraphs = std::make_unique<ModuleGraphState>(vm);
        }
        globalObject->m_moduleGraphs->graphsByLoader.set(loader, graph);
    }
    return graph;
}

Structure* JSModuleGraph::createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
{
    return Structure::create(vm, globalObject, prototype, TypeInfo(ObjectType, StructureFlags), info());
}

JSLexicalEnvironment* JSModuleGraph::overlay() const
{
    if (!m_loader) return nullptr;
    return dynamicDowncast<JSLexicalEnvironment>(m_loader->moduleScope());
}

void JSModuleGraph::keepCommonJSWrapper(VM& vm, CodeBlock* codeBlock)
{
    if (!codeBlock) return;
    Locker locker { cellLock() };
    m_commonJSWrappers.add(codeBlock);
    vm.writeBarrier(this, codeBlock);
}

void JSModuleGraph::keepModuleExecutable(VM& vm, ModuleProgramExecutable* exec, WTF::UniquedStringImpl* key)
{
    if (!exec) return;
    Locker locker { cellLock() };
    m_moduleExecutables.append({ exec, key });
    vm.writeBarrier(this, exec);
}

void JSModuleGraph::clearRegistry()
{
    // Module executables are released when disposed.
    Locker locker { cellLock() };
    m_commonJSWrappers.clear();
    m_moduleExecutables.clear();
}

void JSModuleGraph::clearRequireCache(Zig::GlobalObject* globalObject)
{
    if (auto* map = m_requireMap.get()) {
        map->clear(globalObject);
    }
    m_requireCache.clear();
}

extern "C" void Bun__closeNodeSqliteDatabasesOfGraphContext(WebCore::ScriptExecutionContextIdentifier);
extern "C" void Bun__stopCronJobsOfGraphContext(JSC::JSGlobalObject*, WebCore::ScriptExecutionContextIdentifier);
extern "C" void Bun__cancelReadFilesOfGraphContext(WebCore::ScriptExecutionContextIdentifier);
extern "C" void Bun__closeDuplexTLSOfGraphContext(WebCore::ScriptExecutionContextIdentifier);

extern "C" WebCore::ScriptExecutionContextIdentifier Bun__currentModuleGraphContextId(JSC::JSGlobalObject* globalObject)
{
    auto* zigGlobal = dynamicDowncast<Zig::GlobalObject>(globalObject);
    if (!zigGlobal) return 0;
    if (auto* graph = Bun::currentModuleGraph(zigGlobal))
        return graph->context().identifier();
    return 0;
}

extern "C" bool Bun__isModuleGraphContextStopped(WebCore::ScriptExecutionContextIdentifier contextId)
{
    if (!contextId) return false;
    auto* ctx = WebCore::ScriptExecutionContext::getScriptExecutionContext(contextId);
    return !ctx || ctx->isStopped();
}

void JSModuleGraph::dispose(Zig::GlobalObject* globalObject)
{
    if (disposed()) return;
    clearRegistry();
    clearRequireCache(globalObject);
    auto contextId = m_context->identifier();
    m_context->stopActiveDOMObjects();
    Bun__closeNodeSqliteDatabasesOfGraphContext(contextId);
    Bun__stopCronJobsOfGraphContext(globalObject, contextId);
    Bun__cancelReadFilesOfGraphContext(contextId);
    Bun__closeDuplexTLSOfGraphContext(contextId);
}

JSPromise* JSModuleGraph::import(Zig::GlobalObject* globalObject, JSValue specifier, bool mayBecomeMain)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (disposed()) {
        auto* promise = JSPromise::create(vm, globalObject->promiseStructure());
        ERR::INVALID_STATE(scope, globalObject, "ModuleGraph has been disposed"_s);
        if (scope.exception()) {
            promise->rejectWithCaughtException(vm, scope);
        }
        return promise;
    }

    JSString* keyStr = specifier.toString(globalObject);
    RETURN_IF_EXCEPTION(scope, nullptr);

    if (mayBecomeMain && !m_mainPath) {
        m_mainPath.set(vm, this, keyStr);
    }

    ModuleGraphContextScope ctxScope(globalObject, this);
    SourceOrigin referrer;
    RELEASE_AND_RETURN(scope, m_loader->importModule(globalObject, keyStr, jsUndefined(), referrer));
}

// ── Host functions ───────────────────────────────────────────────────────────────────

JSC_DEFINE_HOST_FUNCTION(jsFunctionIsFrameOfStoppedModuleGraph, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    if (callFrame->argumentCount() < 1) return JSValue::encode(jsBoolean(false));
    JSValue val = callFrame->argument(0);
    if (!val.isObject()) return JSValue::encode(jsBoolean(false));
    auto* graph = dynamicDowncast<JSModuleGraph>(val.getObject());
    if (!graph) {
        auto& vm = globalObject->vm();
        graph = graphFromFrame(vm, val.getObject());
    }
    return JSValue::encode(jsBoolean(graph && graph->disposed()));
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionModuleGraphOfFrame, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    if (callFrame->argumentCount() < 1) return JSValue::encode(jsUndefined());
    JSValue val = callFrame->argument(0);
    if (!val.isObject()) return JSValue::encode(jsUndefined());
    auto& vm = globalObject->vm();
    if (auto* graph = graphFromFrame(vm, val.getObject())) {
        return JSValue::encode(graph);
    }
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionModuleGraphFrameOfFrame, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    if (callFrame->argumentCount() < 1) return JSValue::encode(jsUndefined());
    JSValue val = callFrame->argument(0);
    if (!val.isObject()) return JSValue::encode(jsUndefined());
    auto& vm = globalObject->vm();
    if (auto* frame = findModuleGraphFrameInContext(vm, val)) {
        return JSValue::encode(frame);
    }
    return JSValue::encode(jsUndefined());
}

// ── JS prototype & constructor ───────────────────────────────────────────────────────

JSC_DEFINE_HOST_FUNCTION(jsModuleGraphPrototypeFuncImport, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisGraph = dynamicDowncast<JSModuleGraph>(callFrame->thisValue());
    if (!thisGraph) {
        return throwVMTypeError(globalObject, scope, "Expected ModuleGraph"_s);
    }
    if (callFrame->argumentCount() < 1) {
        return throwVMTypeError(globalObject, scope, "ModuleGraph.import requires a specifier"_s);
    }
    auto* zigGlobal = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    JSPromise* promise = thisGraph->import(zigGlobal, callFrame->argument(0), true);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(promise);
}

JSC_DEFINE_HOST_FUNCTION(jsModuleGraphPrototypeFuncRun, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisGraph = dynamicDowncast<JSModuleGraph>(callFrame->thisValue());
    if (!thisGraph) {
        return throwVMTypeError(globalObject, scope, "Expected ModuleGraph"_s);
    }
    if (thisGraph->disposed()) {
        return ERR::INVALID_STATE(scope, globalObject, "ModuleGraph has been disposed"_s);
    }
    if (callFrame->argumentCount() < 1) {
        return throwVMTypeError(globalObject, scope, "ModuleGraph.run requires a function"_s);
    }
    JSValue fnVal = callFrame->argument(0);
    auto callData = JSC::getCallData(fnVal);
    if (callData.type == CallData::Type::None) {
        return throwVMTypeError(globalObject, scope, "Expected fn to be a function"_s);
    }
    MarkedArgumentBuffer args;
    for (size_t i = 1; i < callFrame->argumentCount(); ++i) {
        args.append(callFrame->argument(i));
    }
    auto* zigGlobal = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    ModuleGraphContextScope ctxScope(zigGlobal, thisGraph);
    JSValue result = JSC::call(globalObject, fnVal, callData, jsUndefined(), args);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(result);
}

JSC_DEFINE_HOST_FUNCTION(jsModuleGraphPrototypeFuncDispose, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisGraph = dynamicDowncast<JSModuleGraph>(callFrame->thisValue());
    if (!thisGraph) {
        return throwVMTypeError(globalObject, scope, "Expected ModuleGraph"_s);
    }
    thisGraph->dispose(uncheckedDowncast<Zig::GlobalObject>(globalObject));
    return JSValue::encode(jsUndefined());
}

extern const JSC::HashTableValue JSModuleGraphPrototypeTableValues[] = {
    { "import"_s, static_cast<unsigned>(PropertyAttribute::Function), NoIntrinsic, { HashTableValue::NativeFunctionType, jsModuleGraphPrototypeFuncImport, 1 } },
    { "run"_s, static_cast<unsigned>(PropertyAttribute::Function), NoIntrinsic, { HashTableValue::NativeFunctionType, jsModuleGraphPrototypeFuncRun, 1 } },
    { "dispose"_s, static_cast<unsigned>(PropertyAttribute::Function), NoIntrinsic, { HashTableValue::NativeFunctionType, jsModuleGraphPrototypeFuncDispose, 0 } },
};

class JSModuleGraphPrototype final : public JSNonFinalObject {
public:
    using Base = JSNonFinalObject;
    static constexpr unsigned StructureFlags = Base::StructureFlags;
    DECLARE_INFO;

    template<typename, SubspaceAccess>
    static GCClient::IsoSubspace* subspaceFor(VM& vm) { return &vm.plainObjectSpace(); }

    static JSModuleGraphPrototype* create(VM& vm, JSGlobalObject* globalObject, Structure* structure)
    {
        auto* proto = new (NotNull, allocateCell<JSModuleGraphPrototype>(vm)) JSModuleGraphPrototype(vm, structure);
        proto->finishCreation(vm, globalObject);
        return proto;
    }

    static Structure* createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
    {
        return Structure::create(vm, globalObject, prototype, TypeInfo(ObjectType, StructureFlags), info());
    }

private:
    JSModuleGraphPrototype(VM& vm, Structure* structure)
        : Base(vm, structure)
    {
    }

    void finishCreation(VM& vm, JSGlobalObject* globalObject)
    {
        Base::finishCreation(vm);
        putDirect(vm, Identifier::fromString(vm, "import"_s), JSFunction::create(vm, globalObject, 1, "import"_s, jsModuleGraphPrototypeFuncImport, ImplementationVisibility::Public));
        putDirect(vm, Identifier::fromString(vm, "run"_s), JSFunction::create(vm, globalObject, 1, "run"_s, jsModuleGraphPrototypeFuncRun, ImplementationVisibility::Public));
        putDirect(vm, Identifier::fromString(vm, "dispose"_s), JSFunction::create(vm, globalObject, 0, "dispose"_s, jsModuleGraphPrototypeFuncDispose, ImplementationVisibility::Public));
        putDirect(vm, vm.propertyNames->toStringTagSymbol, jsNontrivialString(vm, "ModuleGraph"_s), PropertyAttribute::ReadOnly | PropertyAttribute::DontEnum);
        putDirect(vm, vm.propertyNames->disposeSymbol, JSFunction::create(vm, globalObject, 0, "[Symbol.dispose]"_s, jsModuleGraphPrototypeFuncDispose, ImplementationVisibility::Public));
    }
};

const ClassInfo JSModuleGraphPrototype::s_info = { "ModuleGraph"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSModuleGraphPrototype) };

JSC_DEFINE_CUSTOM_GETTER(jsModuleGraphConstructorCurrent, (JSGlobalObject* globalObject, EncodedJSValue, PropertyName))
{
    auto* zigGlobal = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    if (auto* g = currentModuleGraph(zigGlobal)) {
        return JSValue::encode(g);
    }
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(callJSModuleGraph, (JSGlobalObject* globalObject, CallFrame*))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    return throwVMTypeError(globalObject, scope, "Class constructor ModuleGraph cannot be invoked without 'new'"_s);
}

JSC_DEFINE_HOST_FUNCTION(constructJSModuleGraph, (JSGlobalObject* globalObject, CallFrame* callFrame))
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* zigGlobal = uncheckedDowncast<Zig::GlobalObject>(globalObject);

    JSObject* globalsObj = nullptr;
    JSObject* onErrorObj = nullptr;

    if (callFrame->argumentCount() >= 1 && !callFrame->argument(0).isUndefined()) {
        JSValue optsVal = callFrame->argument(0);
        if (!optsVal.isObject()) {
            return throwVMTypeError(globalObject, scope, "ModuleGraph options must be an object"_s);
        }
        JSObject* opts = optsVal.getObject();
        JSValue globalsVal = opts->get(globalObject, Identifier::fromString(vm, "globals"_s));
        RETURN_IF_EXCEPTION(scope, {});
        if (!globalsVal.isUndefined()) {
            if (!globalsVal.isObject()) {
                return throwVMTypeError(globalObject, scope, "ModuleGraph options.globals must be an object"_s);
            }
            globalsObj = globalsVal.getObject();
        }
        JSValue onErrorVal = opts->get(globalObject, Identifier::fromString(vm, "onError"_s));
        RETURN_IF_EXCEPTION(scope, {});
        if (!onErrorVal.isUndefined()) {
            if (!onErrorVal.isCallable()) {
                return throwVMTypeError(globalObject, scope, "ModuleGraph options.onError must be a function"_s);
            }
            onErrorObj = onErrorVal.getObject();
        }
    }

    auto& state = ensureModuleGraphState(zigGlobal);
    JSScope* moduleScope = zigGlobal->globalLexicalEnvironment();
    unsigned overlayShape = 1;

    if (globalsObj) {
        PropertyNameArrayBuilder propNames(vm, PropertyNameMode::Strings, PrivateSymbolMode::Exclude);
        JSObject::getOwnPropertyNames(globalsObj, globalObject, propNames, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, {});

        if (propNames.size() > 0) {
            Vector<Identifier> sortedIds;
            sortedIds.reserveInitialCapacity(propNames.size());
            for (const auto& id : propNames) {
                sortedIds.append(id);
            }
            std::sort(sortedIds.begin(), sortedIds.end(), [](const Identifier& a, const Identifier& b) {
                return WTF::codePointCompareLessThan(a.string(), b.string());
            });

            StringBuilder keyBuilder;
            for (size_t i = 0; i < sortedIds.size(); ++i) {
                if (i > 0) keyBuilder.append('\0');
                keyBuilder.append(sortedIds[i].string());
            }
            String shapeKey = keyBuilder.toString();

            auto shapeIt = state.overlayShapes.find(shapeKey);
            if (shapeIt != state.overlayShapes.end()) {
                overlayShape = shapeIt->value;
            } else {
                overlayShape = state.overlayShapes.size() + 2;
                state.overlayShapes.set(shapeKey, overlayShape);
            }

            SymbolTable* symTable = state.overlaySymbolTables.get(shapeKey);
            if (!symTable) {
                symTable = SymbolTable::create(vm);
                for (const auto& id : sortedIds) {
                    SymbolTableEntry entry(VarOffset(symTable->takeNextScopeOffset(NoLockingNecessary)));
                    symTable->set(NoLockingNecessary, id.impl(), WTF::move(entry));
                }
                state.overlaySymbolTables.set(shapeKey, symTable);
            }

            auto* env = JSLexicalEnvironment::create(vm, zigGlobal, zigGlobal->globalLexicalEnvironment(), symTable, jsUndefined());
            for (size_t i = 0; i < sortedIds.size(); ++i) {
                JSValue v = globalsObj->get(globalObject, sortedIds[i]);
                RETURN_IF_EXCEPTION(scope, {});
                env->variableAt(ScopeOffset(i)).set(vm, env, v);
            }
            moduleScope = env;
        }
    }

    auto* loader = JSModuleLoader::create(zigGlobal, vm, moduleScope);
    auto* structure = zigGlobal->m_JSModuleGraphClassStructure.get(zigGlobal);
    auto* maker = currentModuleGraph(zigGlobal);
    auto* graph = JSModuleGraph::create(vm, zigGlobal, structure, loader, overlayShape, onErrorObj, maker);
    return JSValue::encode(graph);
}

class JSModuleGraphConstructor final : public InternalFunction {
public:
    using Base = InternalFunction;
    static constexpr unsigned StructureFlags = Base::StructureFlags;
    DECLARE_INFO;

    template<typename, SubspaceAccess>
    static GCClient::IsoSubspace* subspaceFor(VM& vm) { return &vm.internalFunctionSpace(); }

    static JSModuleGraphConstructor* create(VM& vm, JSGlobalObject* globalObject, Structure* structure, JSObject* prototype)
    {
        auto* ctor = new (NotNull, allocateCell<JSModuleGraphConstructor>(vm)) JSModuleGraphConstructor(vm, structure);
        ctor->finishCreation(vm, globalObject, prototype);
        return ctor;
    }

    static Structure* createStructure(VM& vm, JSGlobalObject* globalObject, JSValue prototype)
    {
        return Structure::create(vm, globalObject, prototype, TypeInfo(InternalFunctionType, StructureFlags), info());
    }

private:
    JSModuleGraphConstructor(VM& vm, Structure* structure)
        : Base(vm, structure, callJSModuleGraph, constructJSModuleGraph)
    {
    }

    void finishCreation(VM& vm, JSGlobalObject* globalObject, JSObject* prototype)
    {
        Base::finishCreation(vm, 0, "ModuleGraph"_s, PropertyAdditionMode::WithStructureTransition);
        putDirect(vm, vm.propertyNames->prototype, prototype, PropertyAttribute::DontEnum | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
        putDirectCustomAccessor(vm, Identifier::fromString(vm, "current"_s), CustomGetterSetter::create(vm, jsModuleGraphConstructorCurrent, nullptr), PropertyAttribute::ReadOnly | PropertyAttribute::DontDelete | PropertyAttribute::CustomAccessor);
    }
};

const ClassInfo JSModuleGraphConstructor::s_info = { "Function"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(JSModuleGraphConstructor) };

void initJSModuleGraphClassStructure(LazyClassStructure::Initializer& init)
{
    auto* protoStructure = JSModuleGraphPrototype::createStructure(init.vm, init.global, init.global->objectPrototype());
    auto* prototype = JSModuleGraphPrototype::create(init.vm, init.global, protoStructure);
    auto* structure = JSModuleGraph::createStructure(init.vm, init.global, prototype);
    auto* ctorStructure = JSModuleGraphConstructor::createStructure(init.vm, init.global, init.global->functionPrototype());
    auto* constructor = JSModuleGraphConstructor::create(init.vm, init.global, ctorStructure, prototype);
    init.setPrototype(prototype);
    init.setStructure(structure);
    init.setConstructor(constructor);
}

Structure* createModuleGraphFrameStructure(VM& vm, JSGlobalObject* globalObject)
{
    return globalObject->structureCache().emptyObjectStructureForPrototype(globalObject, globalObject->objectPrototype(), 3);
}

JSObject* createAsyncContextFrame(Zig::GlobalObject* globalObject, JSObject* storage, JSValue previous)
{
    auto& vm = JSC::getVM(globalObject);
    Identifier maskedIdent = Identifier::fromString(vm, "masked"_s);
    JSObject* frame = constructEmptyObject(globalObject, globalObject->objectPrototype(), 4);
    frame->putDirect(vm, Identifier::fromString(vm, "storage"_s), storage);
    frame->putDirect(vm, Identifier::fromString(vm, "value"_s), jsUndefined());
    frame->putDirect(vm, Identifier::fromString(vm, "prev"_s), previous);
    JSValue masked = previous.isObject() ? asObject(previous)->getDirect(vm, maskedIdent) : JSValue();
    frame->putDirect(vm, maskedIdent, masked ? masked : jsUndefined());
    return frame;
}

// `graph` null: a frame that leaves the graph's context the frames below are in, keeping their
// AsyncLocalStorage stores.
static JSObject* createModuleGraphFrame(Zig::GlobalObject* globalObject, JSModuleGraph* graph, JSValue previous)
{
    return createAsyncContextFrame(globalObject, graph ? static_cast<JSObject*>(graph) : static_cast<JSObject*>(globalObject), previous);
}

// ── Which graph ──────────────────────────────────────────────────────────────────────

JSModuleGraph* moduleGraphOfLoader(JSGlobalObject* globalObject, JSModuleLoader* loader)
{
    auto* zigGlobal = dynamicDowncast<Zig::GlobalObject>(globalObject);
    if (!zigGlobal) return nullptr;
    return lookupGraphByLoader(zigGlobal, loader);
}

JSModuleGraph* moduleGraphRejecting(Zig::GlobalObject* globalObject)
{
    return currentModuleGraph(globalObject);
}

JSModuleGraph* currentModuleGraph(Zig::GlobalObject* globalObject)
{
    if (!globalObject) return nullptr;
    auto& vm = globalObject->vm();
    JSObject* frame = findModuleGraphFrameInContext(vm, currentAsyncContext(globalObject), globalObject);
    return graphFromFrame(vm, frame);
}

JSModuleGraph* moduleGraphForFunction(JSObject*)
{
    return nullptr;
}

JSObject* currentModuleGraphFrame(Zig::GlobalObject* globalObject)
{
    if (!globalObject) return nullptr;
    return findModuleGraphFrameInContext(globalObject->vm(), currentAsyncContext(globalObject), globalObject);
}

// ── What a graph's require() and import() use ────────────────────────────────────────

JSMap* requireMapOf(Zig::GlobalObject* g, JSModuleGraph* graph)
{
    if (graph) return graph->requireMap();
    return static_cast<JSMap*>(g->requireMap());
}

Zig::BunPlugin::OnLoad::KeysOfFileURLs& keysOfFileURLsOf(Zig::GlobalObject* g, JSModuleGraph* graph)
{
    if (graph) return graph->keysOfFileURLs;
    return g->onLoadPlugins.keysOfFileURLs;
}

Zig::BunPlugin::OnLoad::AnswersForImports& answersForImportsOf(Zig::GlobalObject* g, JSModuleGraph* graph)
{
    if (graph) return graph->answersForImports;
    return g->onLoadPlugins.answersForImports;
}

void forgetAnswerForImport(Zig::GlobalObject* g, JSModuleGraph* graph, const String& key)
{
    auto& answers = answersForImportsOf(g, graph);
    answers.remove(key);
}

void forgetAnswerOfEvaluatedModule(Zig::GlobalObject* g, JSModuleGraph* graph, const String& key)
{
    auto& answers = answersForImportsOf(g, graph);
    answers.remove(key);
}

void throwIfModuleGraphDisposed(JSGlobalObject* globalObject, ThrowScope& scope, JSModuleGraph* graph)
{
    if (graph && graph->disposed()) {
        ERR::INVALID_STATE(scope, globalObject, "ModuleGraph has been disposed"_s);
    }
}

JSModuleLoader* moduleLoaderOf(JSGlobalObject* globalObject, ThrowScope& scope, JSModuleGraph* graph)
{
    if (graph) {
        if (graph->disposed()) {
            ERR::INVALID_STATE(scope, globalObject, "ModuleGraph has been disposed"_s);
            return nullptr;
        }
        return graph->loader();
    }
    return globalObject->moduleLoader();
}

// ── bun test --isolate=modules ───────────────────────────────────────────────────────

JSModuleGraph* testFileModuleGraph(Zig::GlobalObject* globalObject)
{
    if (!globalObject || !globalObject->m_moduleGraphs) return nullptr;
    return globalObject->m_moduleGraphs->testFile.get();
}

JSModuleLoader* testFileModuleLoader(Zig::GlobalObject* globalObject)
{
    if (auto* g = testFileModuleGraph(globalObject)) {
        return g->loader();
    }
    return globalObject->moduleLoader();
}

JSMap* testFileRequireMap(Zig::GlobalObject* globalObject)
{
    if (auto* g = testFileModuleGraph(globalObject)) {
        return g->requireMap();
    }
    return static_cast<JSMap*>(globalObject->requireMap());
}

extern "C" uint32_t Bun__TestFile__enterModuleGraph(Zig::GlobalObject* globalObject)
{
    VM& vm = globalObject->vm();
    auto& state = ensureModuleGraphState(globalObject);
    auto* loader = JSModuleLoader::create(globalObject, vm, globalObject->globalLexicalEnvironment());
    auto* structure = globalObject->m_JSModuleGraphClassStructure.get(globalObject);
    auto* graph = JSModuleGraph::create(vm, globalObject, structure, loader, 1, nullptr, nullptr);
    state.testFile.set(vm, graph);
    if (globalObject->m_nodeModuleConstructor.isInitialized()) {
        JSValue cache = graph->requireCache();
        if (cache) {
            globalObject->m_nodeModuleConstructor.get(globalObject)->putDirect(vm, Identifier::fromString(vm, "_cache"_s), cache);
        }
    }
    return graph->context().identifier();
}

extern "C" void Bun__TestFile__leaveModuleGraph(Zig::GlobalObject* globalObject)
{
    VM& vm = globalObject->vm();
    auto& state = ensureModuleGraphState(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    JSModuleGraph* finished = state.testFile.get();
    if (!finished)
        return;

    constexpr size_t maxFinishedTestFiles = 8;
    if (state.finishedTestFiles.size() == maxFinishedTestFiles)
        state.finishedTestFiles.removeFirst();
    state.finishedTestFiles.append(Strong<JSModuleGraph>(vm, finished));

    state.testFile.clear();
    finished->dispose(globalObject);
    (void)scope.tryClearException();
    globalObject->onLoadPlugins.clear();
    globalObject->onResolvePlugins.clear();
}

// ── Context scopes ───────────────────────────────────────────────────────────────────

// Makes `graph`'s context current; null: the realm's own, out of whatever graph's context is
// current (an event the graph's script dispatches to something of the host's). Returns the async context
// to restore, or the empty value when already there.
static JSValue makeContextCurrent(Zig::GlobalObject* globalObject, JSModuleGraph* graph)
{
    if (!globalObject || currentModuleGraph(globalObject) == graph)
        return {};
    auto* asyncContextData = globalObject->m_asyncContextData.get();
    if (!asyncContextData)
        return {};
    JSValue previous = asyncContextData->getInternalField(0);
    JSObject* frame = createModuleGraphFrame(globalObject, graph, previous);
    asyncContextData->putInternalField(globalObject->vm(), 0, frame);
    return previous;
}

// VirtualMachine::entered_context: makes `context` the one native code entered (0: none) and
// returns the one to put back.
extern "C" uint32_t Bun__VirtualMachine__replaceEnteredContext(void* bunVM, uint32_t context);

ErrorHandlerContextScope::ErrorHandlerContextScope(Zig::GlobalObject* globalObject, JSModuleGraph* owner)
    : m_globalObject(globalObject)
    , m_previous(currentAsyncContext(globalObject))
    , m_previousEntered(globalObject
              ? Bun__VirtualMachine__replaceEnteredContext(
                    globalObject->bunVM(),
                    (owner ? owner->context() : *globalObject->scriptExecutionContext()).identifier())
              : 0)
{
    makeContextCurrent(globalObject, owner);
}

ErrorHandlerContextScope::~ErrorHandlerContextScope()
{
    if (m_globalObject) {
        Bun__VirtualMachine__replaceEnteredContext(m_globalObject->bunVM(), m_previousEntered);
        setCurrentAsyncContext(m_globalObject, m_previous);
    }
}

// As makeContextCurrent, for native code coming from the event loop: what it entered is what a
// microtask checkpoint with no script on the stack resets the async context to.
static JSValue enterContext(Zig::GlobalObject* globalObject, JSModuleGraph* graph)
{
    JSValue previous = makeContextCurrent(globalObject, graph);
    if (previous)
        noteEnteredFromEventLoop(globalObject, currentAsyncContext(globalObject));
    return previous;
}

ModuleGraphContextScope::ModuleGraphContextScope(Zig::GlobalObject* globalObject, JSModuleGraph* graph)
{
    if (graph)
        m_previous = enterContext(globalObject, graph);
    if (m_previous)
        m_globalObject = globalObject;
}

ModuleGraphContextScope::ModuleGraphContextScope(Zig::GlobalObject* globalObject)
    : m_globalObject(globalObject)
    , m_previous(enterContext(globalObject, nullptr))
{
}

static void leaveModuleGraphContext(Zig::GlobalObject* globalObject, JSValue previous)
{
    setCurrentAsyncContext(globalObject, previous);
    noteEnteredFromEventLoop(globalObject, previous);
}

ModuleGraphContextScope::~ModuleGraphContextScope()
{
    if (m_previous && m_globalObject)
        leaveModuleGraphContext(m_globalObject, m_previous);
}

bool shouldDropCallbackOfStoppedModuleGraph(Zig::GlobalObject* globalObject, JSValue asyncContext)
{
    if (!globalObject) return false;
    auto& vm = globalObject->vm();
    JSObject* frame = findModuleGraphFrameInContext(vm, asyncContext, globalObject);
    JSModuleGraph* graph = graphFromFrame(vm, frame);
    return graph && graph->disposed();
}

JSValue asyncContextWithoutModuleGraphs(Zig::GlobalObject* globalObject, JSValue asyncContext)
{
    if (!globalObject || !globalObject->m_moduleGraphs)
        return asyncContext;

    VM& vm = globalObject->vm();
    Identifier storageIdent = Identifier::fromString(vm, "storage"_s);
    Identifier valueIdent = Identifier::fromString(vm, "value"_s);
    Identifier prevIdent = Identifier::fromString(vm, "prev"_s);
    Identifier maskedIdent = Identifier::fromString(vm, "masked"_s);

    auto isModuleGraphFrame = [&](JSObject* frame) {
        JSValue storage = frame->getDirect(vm, storageIdent);
        return storage && (storage == globalObject || dynamicDowncast<JSModuleGraph>(storage));
    };

    // `asyncContext` keeps every frame alive. Frames older than the oldest graph frame are reused as-is. Newer ones are copied.
    Vector<JSObject*, 16> frames;
    size_t framesToRebuild = 0;
    for (JSObject* frame = asyncContext.getObject(); frame;) {
        frames.append(frame);
        if (isModuleGraphFrame(frame))
            framesToRebuild = frames.size();
        JSValue previous = frame->getDirect(vm, prevIdent);
        frame = previous ? previous.getObject() : nullptr;
    }
    if (!framesToRebuild)
        return asyncContext;

    auto getField = [&](JSObject* frame, const Identifier& name) {
        JSValue value = frame->getDirect(vm, name);
        return value ? value : jsUndefined();
    };
    JSValue result = getField(frames[framesToRebuild - 1], prevIdent);
    for (size_t i = framesToRebuild - 1; i--;) {
        JSObject* frame = frames[i];
        if (isModuleGraphFrame(frame))
            continue;
        JSObject* copy = constructEmptyObject(globalObject, globalObject->objectPrototype(), 4);
        copy->putDirect(vm, storageIdent, getField(frame, storageIdent));
        copy->putDirect(vm, valueIdent, getField(frame, valueIdent));
        copy->putDirect(vm, prevIdent, result);
        copy->putDirect(vm, maskedIdent, getField(frame, maskedIdent));
        result = copy;
    }
    return result;
}

// With no script on the stack, a microtask checkpoint resets the async context
// (GlobalObject::drainMicrotasks): inside a scope native code entered, to what it entered.
void noteEnteredFromEventLoop(Zig::GlobalObject* globalObject, JSValue asyncContext)
{
    if (!globalObject)
        return;
    VM& vm = globalObject->vm();
    if (vm.entryScope || !globalObject->m_moduleGraphs)
        return;
    auto& entered = globalObject->m_moduleGraphs->enteredFromEventLoop;
    if (asyncContext.isObject())
        entered.set(vm, asyncContext);
    else
        entered.clear();
}

JSValue moduleGraphAsyncContextAtEventLoop(Zig::GlobalObject* globalObject)
{
    if (!globalObject || !globalObject->m_moduleGraphs) return jsUndefined();
    JSValue val = globalObject->m_moduleGraphs->enteredFromEventLoop.get();
    return val.isEmpty() ? jsUndefined() : val;
}

} // namespace Bun
