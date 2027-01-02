#include "root.h"

#include "ZigGlobalObject.h"
#include "DLHandleMap.h"
#include <JavaScriptCore/ModuleProgramCodeBlock.h>
#include "helpers.h"
#include "JavaScriptCore/ArgList.h"
#include "JavaScriptCore/JSCellButterfly.h"
#include "wtf/text/Base64.h"
#include "JavaScriptCore/BuiltinNames.h"
#include "JavaScriptCore/CallData.h"
#include "JavaScriptCore/TopExceptionScope.h"
#include "JavaScriptCore/ClassInfo.h"
#include "JavaScriptCore/CodeBlock.h"
#include "JavaScriptCore/Completion.h"
#include "JavaScriptCore/DeferredWorkTimer.h"
#include "JavaScriptCore/Error.h"
#include "JavaScriptCore/ErrorInstance.h"
#include "JavaScriptCore/Exception.h"
#include "JavaScriptCore/ExceptionScope.h"
#include "JavaScriptCore/FunctionConstructor.h"
#include "JavaScriptCore/FunctionPrototype.h"
#include "JavaScriptCore/GetterSetter.h"
#include "JavaScriptCore/GlobalObjectMethodTable.h"
#include "JavaScriptCore/Heap.h"
#include "JavaScriptCore/DeferGCInlines.h"
#include "JavaScriptCore/Identifier.h"
#include "JavaScriptCore/InitializeThreading.h"
#include "JavaScriptCore/InternalFieldTuple.h"
#include "JavaScriptCore/InternalFunction.h"
#include "JavaScriptCore/JSArray.h"
#include "JavaScriptCore/JSCast.h"
#include "JavaScriptCore/JSCJSValue.h"
#include "JavaScriptCore/JSGlobalProxyInlines.h"
#include "JavaScriptCore/JSPromise.h"
#include "JavaScriptCore/JSLock.h"
#include "JavaScriptCore/JSMap.h"
#include "JavaScriptCore/JSMicrotask.h"
#include "JavaScriptCore/MicrotaskQueue.h"
#include "JavaScriptCore/JSModuleLoader.h"
#include "JavaScriptCore/CyclicModuleRecord.h"
#include "JavaScriptCore/ModuleRegistryEntry.h"
#include "JavaScriptCore/JSModuleNamespaceObject.h"
#include "JavaScriptCore/JSModuleNamespaceObjectInlines.h"
#include "JavaScriptCore/JSModuleRecord.h"
#include "JavaScriptCore/JSNativeStdFunction.h"
#include "JavaScriptCore/JSIteratorPrototype.h"
#include "JavaScriptCore/JSObject.h"
#include "JavaScriptCore/JSObjectInlines.h"
#include "JavaScriptCore/JSPromise.h"
#include "JavaScriptCore/JSSourceCode.h"
#include "JavaScriptCore/JSString.h"
#include "JavaScriptCore/JSWeakMap.h"
#include "JavaScriptCore/LazyClassStructure.h"
#include "JavaScriptCore/LazyClassStructureInlines.h"
#include "JavaScriptCore/ObjectConstructor.h"
#include "JavaScriptCore/JSBasePrivate.h"
#include "JavaScriptCore/ScriptExecutable.h"
#include "JavaScriptCore/ScriptFetchParameters.h"
#include "JavaScriptCore/SourceOrigin.h"
#include "JavaScriptCore/StackFrame.h"
#include "JavaScriptCore/StackVisitor.h"
#include "JavaScriptCore/VM.h"
#include "AddEventListenerOptions.h"
#include "AsyncContextFrame.h"
#include "BunClientData.h"
#include "BunIDLConvert.h"
#include "BunObject.h"
#include "GeneratedBunObject.h"
#include "BunPlugin.h"
#include "ModuleGraph.h"
#include "PathInlines.h"
#include "BunProcess.h"
#include "BunSecureContextCache.h"
#include "NodeV8.h"
#include "ProcessIdentifier.h"
#include "BunWorkerGlobalScope.h"
#if ENABLE(AOT)
#include "BunCompiledModules.h"
#include <JavaScriptCore/AOTRealmStartup.h>
#endif
#include "CallSite.h"
#include "CallSitePrototype.h"
#include "FormatStackTraceForJS.h"
#include "JSCommonJSModule.h"
#include "JSCommonJSExtensions.h"
#include "CodeGenerationFromStrings.h"
#include "ConsoleObject.h"
#include "DOMWrapperWorld-class.h"
#include "ErrorStackTrace.h"
#include "IDLTypes.h"
#include "ImportMetaObject.h"
#include "JS2Native.h"
#include "JSAbortAlgorithm.h"
#include "JSAbortController.h"
#include "JSAbortSignal.h"
#include "JSCompressionStream.h"
#include "JSDecompressionStream.h"
#include "JSBroadcastChannel.h"
#include "JSBuffer.h"
#include "JSBufferList.h"
#include "webcore/JSMIMEBindings.h"
#include "JSByteLengthQueuingStrategy.h"
#include "JSCloseEvent.h"
#include "JSCommonJSExtensions.h"
#include "JSCountQueuingStrategy.h"
#include "JSCustomEvent.h"
#include "JSDOMConvertBase.h"
#include "JSDOMConvertUnion.h"
#include "JSDOMException.h"
#include "JSDOMFile.h"
#include "JSDOMFormData.h"
#include "JSDOMURL.h"
#include "JSEnvironmentVariableMap.h"
#include "JSErrorEvent.h"
#include "JSEvent.h"
#include "JSEventEmitter.h"
#include "JSEventListener.h"
#include "JSEventTarget.h"
#include "JSFetchHeaders.h"
#include "JSFFIFunction.h"
#include "webcore/JSMIMEParams.h"
#include "webcore/JSMIMEType.h"
#include "JSMessageChannel.h"
#include "JSMessageEvent.h"
#include "JSMessagePort.h"
#include "JSNextTickQueue.h"
#include "JSSocketHandlers.h"
#include "JSPerformance.h"
#include "JSPerformanceEntry.h"
#include "JSPerformanceMark.h"
#include "JSPerformanceMeasure.h"
#include "JSPerformanceObserver.h"
#include "JSPerformanceObserverEntryList.h"
#include "JSReadableByteStreamController.h"
#include "JSReadableStream.h"
#include "JSReadableStreamBYOBReader.h"
#include "JSReadableStreamBYOBRequest.h"
#include "JSReadableStreamDefaultController.h"
#include "JSReadableStreamDefaultReader.h"
#include "JSSink.h"
#include "JSSocketAddressDTO.h"
#include "JSReactElement.h"
#include "BunMarkdownMeta.h"
#include "JSSQLStatement.h"
#include "sqlite/NodeSqlite.h"
#include "JSStringDecoder.h"
#include "JSTextEncoder.h"
#include "JSTextEncoderStream.h"
#include "JSTextDecoderStream.h"

namespace WebCore {
JSC_DECLARE_HOST_FUNCTION(TextDecoderPrototype__decodeCallback);
}
#include "JSTransformStream.h"
#include "JSTransformStreamDefaultController.h"
#include "JSURLPattern.h"
#include "JSURLSearchParams.h"
#include "JSWasmStreamingCompiler.h"
#include <JavaScriptCore/WebAssemblyCompileOptions.h>
#include "JSWebSocket.h"
#include "JSWorker.h"
#include "JSWritableStream.h"
#include "JSWritableStreamDefaultController.h"
#include "JSWritableStreamDefaultWriter.h"
#include "libusockets.h"
#include "ModuleLoader.h"
#include "napi_external.h"
#include "napi_handle_scope.h"
#include "napi_type_tag.h"
#include "NativePromiseContext.h"
#include "napi.h"
#include "NodeHTTP.h"
#include "NodeVM.h"
#include "Performance.h"
#include "ProcessBindingConstants.h"
#include "ProcessBindingTTYWrap.h"
#include "ReadableStream.h"
#include "SerializedScriptValue.h"
#include "StructuredClone.h"
#include "WebCoreJSBuiltins.h"
#include "webcrypto/JSCryptoKey.h"
#include "webcrypto/JSSubtleCrypto.h"
#include "ZigGeneratedClasses.h"
#include "ZigSourceProvider.h"
#include "UtilInspect.h"
#include "Base64Helpers.h"
#include "wtf/text/OrdinalNumber.h"
#include "ErrorCode.h"
#include "v8/shim/GlobalInternals.h"
#include "EventLoopTask.h"
#include "NodeModuleModule.h"
#include <JavaScriptCore/JSCBytecodeCacheVersion.h>
#include "JSPerformanceServerTiming.h"
#include "JSPerformanceResourceTiming.h"
#include "JSPerformanceTiming.h"
#include "JSX509Certificate.h"
#include "JSBakeResponse.h"
#include "JSSign.h"
#include "JSVerify.h"
#include "JSHmac.h"
#include "JSHash.h"
#include "JSDiffieHellman.h"
#include "JSDiffieHellmanGroup.h"
#include "JSECDH.h"
#include "JSCipher.h"
#include "JSKeyObject.h"
#include "JSSecretKeyObject.h"
#include "JSAsymmetricKeyObjectPrototype.h"
#include "JSPublicKeyObject.h"
#include "JSPrivateKeyObject.h"
#include "webcore/JSMIMEParams.h"
#include "JSNodePerformanceHooksHistogram.h"
#include "JSS3File.h"
#include "S3Error.h"
#include "ProcessBindingBuffer.h"
#include "NodeValidator.h"
#include "ProcessBindingFs.h"
#include "ProcessBindingHTTPParser.h"
#include "node/NodeTimers.h"
#include "JSConnectionsList.h"
#include "JSHTTPParser.h"
#include <exception>
#include <mutex>
#include "JSBunRequest.h"
#include "ServerRouteList.h"

#if ENABLE(REMOTE_INSPECTOR)
#include "JavaScriptCore/RemoteInspectorServer.h"
#endif

#include "NodeFSStatBinding.h"
#include "NodeFSStatFSBinding.h"
#include "NodeDirent.h"
#include "../../runtime/webview/JSWebView.h"

#if !OS(WINDOWS)
#include <dlfcn.h>
#endif

#include <wtf/NumberOfCores.h>

using namespace Bun;

BUN_DECLARE_HOST_FUNCTION(Bun__NodeUtil__jsParseArgs);
BUN_DECLARE_HOST_FUNCTION(BUN__HTTP2__getUnpackedSettings);
BUN_DECLARE_HOST_FUNCTION(BUN__HTTP2_getPackedSettings);
BUN_DECLARE_HOST_FUNCTION(BUN__HTTP2_assertSettings);

JSC_DECLARE_HOST_FUNCTION(jsFunctionMakeAbortError);

using JSGlobalObject = JSC::JSGlobalObject;
using Exception = JSC::Exception;
using JSValue = JSC::JSValue;
using JSString = JSC::JSString;
using JSModuleLoader = JSC::JSModuleLoader;
using JSModuleRecord = JSC::JSModuleRecord;
using Identifier = JSC::Identifier;
using SourceOrigin = JSC::SourceOrigin;
using JSObject = JSC::JSObject;
using JSNonFinalObject = JSC::JSNonFinalObject;
namespace JSCastingHelpers = JSC::JSCastingHelpers;
// #include <iostream>

Structure* createMemoryFootprintStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject);

#ifndef BUN_WEBKIT_VERSION
#ifndef ASSERT_ENABLED
#warning "BUN_WEBKIT_VERSION is not defined. WebKit's cmakeconfig.h is supposed to define that. If you're building a release build locally, ignore this warning. If you're seeing this warning in CI, please file an issue."
#endif

#define WEBKIT_BYTECODE_CACHE_HASH_KEY __TIMESTAMP__
#else
#define WEBKIT_BYTECODE_CACHE_HASH_KEY BUN_WEBKIT_VERSION
#endif
static consteval unsigned getWebKitBytecodeCacheVersion()
{
    return WTF::SuperFastHash::computeHash(WEBKIT_BYTECODE_CACHE_HASH_KEY);
}
#undef WEBKIT_BYTECODE_CACHE_HASH_KEY

extern "C" unsigned getJSCBytecodeCacheVersion()
{
    return getWebKitBytecodeCacheVersion();
}

// Declare fuzzilli function registration from FuzzilliREPRL.cpp
#ifdef FUZZILLI_ENABLED
extern "C" void Bun__REPRL__registerFuzzilliFunctions(Zig::GlobalObject*);
#endif

// bun_icu_default_locale.cpp
extern "C" void Bun__ensureICUDefaultLocale();

#if OS(DARWIN)
#include <crt_externs.h>
#elif !OS(WINDOWS)
extern "C" char** environ;
#endif

namespace Bun {
void initializeCellCage();
void requireCellCage(JSC::VM&);
}

extern "C" void JSCInitialize(const char* envp[], size_t envc, void (*onCrash)(const char* ptr, size_t length), bool evalMode, bool shortLivedGlobals, bool runsCompiledCode)
{
    static std::once_flag jsc_init_flag;
    // NOLINTBEGIN
    std::call_once(jsc_init_flag, [evalMode, shortLivedGlobals, runsCompiledCode, envp, envc, onCrash]() {
        Bun__ensureICUDefaultLocale();
        JSC::Config::enableRestrictedOptions();

        std::set_terminate([]() { Zig__GlobalObject__onCrash(); });
        WTF::initializeMainThread();

#if ASAN_ENABLED && OS(LINUX)
        {
            JSC::Options::AllowUnfinalizedAccessScope scope;

            // ASAN interferes with JSC's signal handlers
            JSC::Options::useWasmFaultSignalHandler() = false;
            JSC::Options::useWasmFastMemory() = false;
        }
#endif

#if !OS(WINDOWS)
        // Hide JSC_* environment variables while JSC::Options::initialize() runs so
        // only BUN_JSC_* options take effect, without mutating std.os.environ.
#if OS(DARWIN)
        char*** environPtr = _NSGetEnviron();
#else
        char*** environPtr = &environ;
#endif
        char** savedEnviron = environPtr ? *environPtr : nullptr;
        WTF::Vector<char*> filteredEnviron;
        if (savedEnviron) {
            bool hasJscEnv = false;
            for (char** p = savedEnviron; *p; ++p) {
                if (strncmp(*p, "JSC_", 4) == 0) {
                    hasJscEnv = true;
                    break;
                }
            }
            if (hasJscEnv) {
                for (char** p = savedEnviron; *p; ++p) {
                    if (strncmp(*p, "JSC_", 4) != 0)
                        filteredEnviron.append(*p);
                }
                filteredEnviron.append(nullptr);
                *environPtr = filteredEnviron.mutableSpan().data();
            }
        }
#endif

        // Use JSC::initialize with a callback to set Options during initialization.
        // The callback runs BEFORE IPInt::initialize() so we can configure WASM options early.
        JSC::initialize([&] {
            JSC::Options::useWasm() = true;
            JSC::Options::useJIT() = true;
            JSC::Options::useBBQJIT() = true;
            JSC::Options::useConcurrentJIT() = !evalMode;
            if (evalMode) {
                JSC::Options::useConcurrentGC() = false;
                JSC::Options::numberOfGCMarkers() = 1;
            }
            // JSC::Options::useSigillCrashAnalyzer() = true;
            JSC::Options::useSourceProviderCache() = true;
            // JSC::Options::useUnlinkedCodeBlockJettisoning() = false;
            // JSModuleLoader is now a JSCell (not a JSObject) so exposing it as
            // the global `Loader` would let user code dereference a non-object
            // and trip JSValue::synthesizePrototype's isSymbol() debug assert.
            JSC::Options::exposeInternalModuleLoader() = false;
            JSC::Options::alwaysUseSharedArrayBuffer() = true;
            JSC::Options::useJITCage() = false;
            JSC::Options::useShadowRealm() = true;
            JSC::Options::useV8DateParser() = true;
            JSC::Options::defaultErrorStackTraceLimit() = DEFAULT_ERROR_STACK_TRACE_LIMIT;
            JSC::Options::evalMode() = evalMode;
            // `bun test --isolate`: FTL code dies with each file's global, so only tier up code hot enough to pay that back within one file.
            if (shortLivedGlobals) {
                JSC::Options::thresholdForFTLOptimizeAfterWarmUp() = 1000000;
            }
            JSC::Options::heapGrowthSteepnessFactor() = 1.0;
            JSC::Options::heapGrowthMaxIncrease() = 2.0;
            JSC::Options::useAsyncStackTrace() = true;
            JSC::Options::useExplicitResourceManagement() = true;
            JSC::Options::useTemporal() = true;
            // Match Node.js (where --js-nonextensible-applies-to-private is off by default).
            JSC::Options::useNonExtensibleAppliesToPrivate() = false;
            JSC::Options::useAOT() = runsCompiledCode;
            JSC::dangerouslyOverrideJSCBytecodeCacheVersion(getWebKitBytecodeCacheVersion());

#ifdef BUN_DEBUG
            JSC::Options::showPrivateScriptsInStackTraces() = true;
#endif

            if (envc > 0) [[likely]] {
                auto envc_copy = envc;
                while (envc_copy--) {
                    const char* env = (const char*)envp[envc_copy];
                    // need to check for \0 so we might as well make this single pass
                    // strlen would check the end of the string
                    if (!(env[0] == 'B' && env[1] == 'U' && env[2] == 'N' && env[3] == '_' && env[4] == 'J' && env[5] == 'S' && env[6] == 'C' && env[7] == '_')) [[likely]] {
                        continue;
                    }

                    if (!JSC::Options::setOption(env + 8)) [[unlikely]] {
                        onCrash(env, strlen(env));
                    }
                }
            }
            // $vm, which an engine built with assertions has, evaluates strings and makes global objects
            // that are not Bun's, where eval is on. After the loop: BUN_JSC_useDollarVM does not bring it back.
            if (Bun::codeGenerationFromStrings() != Bun::CodeGenerationFromStrings::Allowed) [[unlikely]]
                JSC::Options::useDollarVM() = false;
            if (!JSC::Options::useWasmIPInt() && (!JSC::Options::useBBQJIT() || !JSC::Options::useJIT())) [[unlikely]] {
                const char* badEnv = "BUN_JSC_useWasmIPInt=0";
                onCrash(badEnv, strlen(badEnv));
            }
            if (runsCompiledCode) {
                JSC::Options::useShadowRealm() = false;
            }
            JSC::Options::assertOptionsAreCoherent();
        }); // end JSC::initialize lambda

        if (runsCompiledCode) {
            Bun::initializeCellCage();
        }

#if !OS(WINDOWS)
        if (!filteredEnviron.isEmpty())
            *environPtr = savedEnviron;
#endif
    }); // end std::call_once lambda

    // NOLINTEND
}

extern "C" void* Bun__getVM();

extern "C" void Bun__setDefaultGlobalObject(Zig::GlobalObject* globalObject);

// Declare the Zig functions for LazyProperty initializers
extern "C" JSC::EncodedJSValue BunObject__createBunStdin(JSC::JSGlobalObject*);
extern "C" JSC::EncodedJSValue BunObject__createBunStderr(JSC::JSGlobalObject*);
extern "C" JSC::EncodedJSValue BunObject__createBunStdout(JSC::JSGlobalObject*);

static void checkIfNextTickWasCalledDuringMicrotask(JSC::VM& vm)
{
    auto* globalObject = defaultGlobalObject();
    auto queue = globalObject->m_nextTickQueue.get();
    globalObject->resetOnEachMicrotaskTick();
    if (queue && !queue->isEmpty()) {
        queue->drain(vm, globalObject);
    }
}

static void cleanupAsyncHooksData(JSC::VM& vm)
{
    auto* globalObject = defaultGlobalObject();
    globalObject->m_asyncContextData.get()->putInternalField(vm, 0, jsUndefined());
    globalObject->asyncHooksNeedsCleanup = false;
    vm.requestMicrotaskTickCallback();
    vm.setMicrotaskTickCallback(&checkIfNextTickWasCalledDuringMicrotask);
    checkIfNextTickWasCalledDuringMicrotask(vm);
}

GlobalObject* GlobalObject::create(JSC::VM& vm, JSC::Structure* structure)
{
    GlobalObject* ptr = new (NotNull, JSC::allocateCell<GlobalObject>(vm)) GlobalObject(vm, structure, &globalObjectMethodTable());
    ptr->finishCreation(vm);
    return ptr;
}

GlobalObject* GlobalObject::create(JSC::VM& vm, JSC::Structure* structure, uint32_t scriptExecutionContextId)
{
    GlobalObject* ptr = new (NotNull, JSC::allocateCell<GlobalObject>(vm)) GlobalObject(vm, structure, scriptExecutionContextId, &globalObjectMethodTable());
    ptr->finishCreation(vm);
    return ptr;
}

GlobalObject* GlobalObject::create(JSC::VM& vm, JSC::Structure* structure, const JSC::GlobalObjectMethodTable* methodTable)
{
    GlobalObject* ptr = new (NotNull, JSC::allocateCell<GlobalObject>(vm)) GlobalObject(vm, structure, methodTable);
    ptr->finishCreation(vm);
    return ptr;
}

GlobalObject* GlobalObject::create(JSC::VM& vm, JSC::Structure* structure, uint32_t scriptExecutionContextId, const JSC::GlobalObjectMethodTable* methodTable)
{
    GlobalObject* ptr = new (NotNull, JSC::allocateCell<GlobalObject>(vm)) GlobalObject(vm, structure, scriptExecutionContextId, methodTable);
    ptr->finishCreation(vm);
    return ptr;
}

JSC::Structure* GlobalObject::createStructure(JSC::VM& vm)
{
    auto* structure = JSC::Structure::create(vm, nullptr, jsNull(), JSC::TypeInfo(JSC::GlobalObjectType, StructureFlags & ~IsImmutablePrototypeExoticObject), info());
    structure->setTransitionWatchpointIsLikelyToBeFired(true);
    return structure;
}

void Zig::GlobalObject::resetOnEachMicrotaskTick()
{
    auto& vm = this->vm();
    vm.requestMicrotaskTickCallback();
    if (this->asyncHooksNeedsCleanup) {
        vm.setMicrotaskTickCallback(&cleanupAsyncHooksData);
    } else {
        vm.setMicrotaskTickCallback(&checkIfNextTickWasCalledDuringMicrotask);
    }
}

extern "C" size_t Bun__reported_memory_size;

// executionContextId: -1 for main thread
// executionContextId: maxInt32 for macros
// executionContextId: >-1 for workers
extern "C" JSC::JSGlobalObject* Zig__GlobalObject__create(void* console_client, int32_t executionContextId, bool miniMode, bool evalMode, void* worker_ptr)
{
    auto heapSize = miniMode ? JSC::HeapType::Small : JSC::HeapType::Large;
    RefPtr<JSC::VM> vmPtr = JSC::VM::tryCreate(heapSize);
    if (!vmPtr) [[unlikely]] {
        BUN_PANIC("Failed to allocate JavaScriptCore Virtual Machine. Did your computer run out of memory? Or maybe you compiled Bun with a mismatching libc++ version or compiler?");
    }
    vmPtr->refSuppressingSaferCPPChecking();
    JSC::VM& vm = *vmPtr;
    // This must happen before JSVMClientData::create
    vm.heap.acquireAccess();
    JSC::JSLockHolder locker(vm);

    {
        const char* disable_stop_if_necessary_timer = getenv("BUN_DISABLE_STOP_IF_NECESSARY_TIMER");
        // Keep stopIfNecessaryTimer enabled by default when either:
        // - `--smol` is passed
        // - The machine has less than 4GB of RAM
        bool shouldDisableStopIfNecessaryTimer = !miniMode;

        if (disable_stop_if_necessary_timer) {
            const char value = disable_stop_if_necessary_timer[0];
            if (value == '0') {
                shouldDisableStopIfNecessaryTimer = false;
            } else if (value == '1') {
                shouldDisableStopIfNecessaryTimer = true;
            }
        }

        if (shouldDisableStopIfNecessaryTimer) {
            vm.heap.disableStopIfNecessaryTimer();
        }

        // This is used to tell us in the crash reporter how much RSS the system has.
        //
        // JSC already calls this inside JSC::VM::tryCreate and it's cached
        // internally, so there's little cost to calling this multiple times.
        Bun__reported_memory_size = WTF::ramSize();
    }

    // Every JS VM's RunLoop should use Bun's RunLoop implementation
    ASSERT(vmPtr->runLoop().kind() == WTF::RunLoop::Kind::Bun);

    WebCore::JSVMClientData::create(&vm, Bun__getVM());

    const auto createGlobalObject = [&]() -> Zig::GlobalObject* {
        if (executionContextId == std::numeric_limits<int32_t>::max() || executionContextId > 1) [[unlikely]] {
            auto* structure = Zig::GlobalObject::createStructure(vm);
            if (!structure) [[unlikely]] {
                return nullptr;
            }
            return Zig::GlobalObject::create(
                vm,
                structure,
                static_cast<ScriptExecutionContextIdentifier>(executionContextId));
        } else if (evalMode) {
            auto* structure = Zig::EvalGlobalObject::createStructure(vm);
            if (!structure) [[unlikely]] {
                return nullptr;
            }
            return Zig::EvalGlobalObject::create(
                vm,
                structure,
                &Zig::EvalGlobalObject::globalObjectMethodTable());

        } else {
            auto* structure = Zig::GlobalObject::createStructure(vm);
            if (!structure) [[unlikely]] {
                return nullptr;
            }
            return Zig::GlobalObject::create(
                vm,
                structure);
        }
    };

    Bun::requireCellCage(vm);

    auto* globalObject = createGlobalObject();
    if (!globalObject) [[unlikely]] {
        BUN_PANIC("Failed to allocate JavaScript global object. Did your computer run out of memory?");
    }

    globalObject->setConsole(console_client);
    globalObject->isThreadLocalDefaultGlobalObject = true;
    Bun__setDefaultGlobalObject(globalObject);
    JSC::gcProtect(globalObject);

#ifdef FUZZILLI_ENABLED
    Bun__REPRL__registerFuzzilliFunctions(static_cast<Zig::GlobalObject*>(globalObject));
#endif

    vm.setOnComputeErrorInfo(computeErrorInfoWrapperToString);
    vm.setOnComputeErrorInfoJSValue(computeErrorInfoWrapperToJSValue);
    vm.setComputeLineColumnWithSourcemap(computeLineColumnWithSourcemap);
    vm.requestMicrotaskTickCallback();
    vm.setMicrotaskTickCallback(&checkIfNextTickWasCalledDuringMicrotask);

    if (executionContextId > -1) {
        const auto initializeWorker = [&](WebCore::Worker& worker) -> void {
            auto& options = worker.options();

            if (options.sharedEnv) {
                RefPtr<Bun::SharedEnvStore> sharedEnv = std::exchange(options.sharedEnv, nullptr);
                globalObject->setSharedEnvStore(sharedEnv.copyRef());
                auto catchScope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
                if (JSValue envVal = Bun::createEnvironmentVariablesMap(globalObject, sharedEnv.releaseNonNull())) {
                    globalObject->m_processEnvObject.set(vm, globalObject, envVal.getObject());
                }
                if (catchScope.exception())
                    catchScope.clearException();
            } else if (options.env.has_value()) {
                HashMap<String, String> map = *std::exchange(options.env, std::nullopt);
                auto catchScope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
                if (JSValue envVal = Bun::createEnvironmentVariablesMap(globalObject, WTF::move(map))) {
                    globalObject->m_processEnvObject.set(vm, globalObject, envVal.getObject());
                }
                if (catchScope.exception())
                    catchScope.clearException();
            }

            // Ensure that the TerminationException singleton is constructed. Workers need this so
            // that we can request their termination from another thread. For the main thread, we
            // can delay this until we are actually requesting termination (until and unless we ever
            // do need to request termination from another thread).
            vm.ensureTerminationException();
            // Do not call vm.forbidExecutionOnTermination() here: node:vm timeouts
            // inside workers use TerminationException and clear it; worker teardown
            // calls vm.setExecutionForbidden() explicitly in WebWorker__teardownJSCVM.
        };

        if (auto* worker = static_cast<WebCore::Worker*>(worker_ptr)) {
            initializeWorker(*worker);
        }
    }

    return globalObject;
}

void GlobalObject::setSharedEnvStore(RefPtr<Bun::SharedEnvStore>&& store)
{
    m_sharedEnvStore = WTF::move(store);
}

extern "C" void Zig__GlobalObject__stopActiveDOMObjectsForTestIsolation(Zig::GlobalObject* globalObject)
{
    if (auto* ctx = globalObject->scriptExecutionContext()) {
        ctx->markTerminating();
    }
}

extern "C" void Zig__GlobalObject__retireForTestIsolation(Zig::GlobalObject* globalObject)
{
    globalObject->setMicrotaskRunnability(JSC::QueuedTaskResult::Discard);
    for (auto& weakChild : globalObject->m_nodeVMGlobalObjects) {
        if (auto* child = weakChild.get())
            child->setMicrotaskRunnability(JSC::QueuedTaskResult::Discard);
    }
    globalObject->m_nodeVMGlobalObjects.clear();
    if (auto* ctx = globalObject->scriptExecutionContext()) {
        ctx->markTerminating();
    }
}

extern "C" void Zig__GlobalObject__retireDerivedRealmsForTestIsolation(Zig::GlobalObject* globalObject)
{
    for (auto& weakChild : globalObject->m_nodeVMGlobalObjects) {
        if (auto* child = weakChild.get())
            child->setMicrotaskRunnability(JSC::QueuedTaskResult::Discard);
    }
    globalObject->m_nodeVMGlobalObjects.clear();
}

// Create a fresh Zig::GlobalObject on the *same* JSC::VM as `oldGlobal`, then unprotect
// the old one so GC can reclaim its module graph. Used by `bun test --isolate` to give
// each test file a clean global without paying for a new JSC::VM.
extern "C" JSC::JSGlobalObject* Zig__GlobalObject__createForTestIsolation(Zig::GlobalObject* oldGlobal, void* console_client)
{
    JSC::VM& vm = oldGlobal->vm();
    JSC::JSLockHolder locker(vm);

    // `JSGlobalObject::finishCreation` → `init()` performs hundreds of allocations
    // before every lazy/write-barrier member of the Bun subclass has been wired up.
    // Unlike the initial VM global (created before any user code can run and
    // therefore before any concurrent GC is in flight), this one is created while
    // the previous global's graph is live and the heap is warm, so the concurrent
    // marker is far more likely to pick the half-initialized object off the stack
    // and walk it. Deferring GC across the swap keeps the marker from observing the
    // new global (or the mid-swap pair) until both are in a consistent state; the
    // deferred collection fires on scope exit, by which point the new global is
    // gcProtect()'d and the old one is cleanly unprotected.
    JSC::DeferGC deferGC(vm);

    // The new global must inherit the old one's ScriptExecutionContext identifier so that
    // `Bun.isMainThread` (identifier == 1) and cross-thread task dispatch keep working.
    // Move the old context to a fresh identifier first to free the slot.
    auto* oldContext = oldGlobal->scriptExecutionContext();
    const auto inheritedId = oldContext->identifier();
    oldContext->removeFromContextsMap();
    oldContext->regenerateIdentifier();

    auto* structure = Zig::GlobalObject::createStructure(vm);
    if (!structure) [[unlikely]] {
        BUN_PANIC("Failed to allocate global object structure for test isolation");
    }
    auto* globalObject = Zig::GlobalObject::create(vm, structure, inheritedId);
    if (!globalObject) [[unlikely]] {
        BUN_PANIC("Failed to allocate global object for test isolation");
    }

    globalObject->setConsole(console_client);
    globalObject->isThreadLocalDefaultGlobalObject = true;
    Bun__setDefaultGlobalObject(globalObject);
    vm.requestMicrotaskTickCallback();
    vm.setMicrotaskTickCallback(&checkIfNextTickWasCalledDuringMicrotask);
    JSC::gcProtect(globalObject);

    // NapiEnv holds a raw Zig::GlobalObject*; deferred napi finalizers for
    // the old global's objects run on the next event-loop tick — after this
    // function returns and the old global is collectable — and would write
    // into the dead cell via NapiHandleScope::open. Point those envs at the
    // new global and adopt the refs before unprotecting the old one.
    globalObject->adoptNapiEnvsForTestIsolation(oldGlobal);

    // The plugin registries hold Strong<> roots into the old realm; owned by the global itself,
    // they would keep it (and everything it loaded) alive for the rest of the run.
    oldGlobal->onLoadPlugins.clear();
    oldGlobal->onResolvePlugins.clear();
    // Drop the finished file's module registry and require.cache now rather than whenever the
    // old global happens to die. JSC's CodeCache and Bun's RuntimeTranspilerCache are VM/process
    // scoped and survive.
    {
        auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
        oldGlobal->clearModuleRegistry();
        scope.assertNoExceptionExceptTermination();
    }
    oldGlobal->isThreadLocalDefaultGlobalObject = false;
    JSC::gcUnprotect(oldGlobal);

    return globalObject;
}

JSC_DEFINE_HOST_FUNCTION(functionFulfillModuleSync,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callFrame))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSValue keyAny = callFrame->argument(0);
    JSC::JSString* moduleKeyString = keyAny.toString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    WTF::String moduleKey = moduleKeyString->value(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    if (moduleKey.endsWith(".node"_s)) {
        throwException(globalObject, scope, createTypeError(globalObject, "To load Node-API modules, use require() or process.dlopen instead of importSync."_s));
        return {};
    }

    auto specifier = Bun::toString(moduleKey);
    ErrorableResolvedSource res;
    res.success = false;
    // zero-initialize entire result union. zeroed BunString has BunStringTag::Dead, and zeroed
    // EncodedJSValues are empty, which our code should be handling
    memset(&res.result, 0, sizeof res.result);

    JSValue result = Bun::fetchESMSourceCodeSync(
        globalObject,
        moduleKeyString,
        &res,
        &specifier,
        &specifier,
        nullptr);

    if (scope.exception() || !result) {
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::jsUndefined()));
    }

    globalObject->moduleLoader()->provideFetch(globalObject, JSC::Identifier::fromString(vm, moduleKey), JSC::ScriptFetchParameters::Type::JavaScript, uncheckedDowncast<JSC::JSSourceCode>(result));
    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::jsUndefined()));
}

static bool isModuleEvaluated(JSC::AbstractModuleRecord* record)
{
    if (!record)
        return false;
    if (auto* cyclic = dynamicDowncast<JSC::CyclicModuleRecord>(record))
        return cyclic->status() == JSC::CyclicModuleRecord::Status::Evaluated && !cyclic->evaluationError();
    // SyntheticModuleRecord is "evaluated" once linked (it has an environment).
    return record->moduleEnvironmentMayBeNull() != nullptr;
}

static bool leadsToRunningCommonJSFile(Zig::GlobalObject* globalObject, JSC::JSModuleLoader* loader, const JSC::Identifier& rootKey, JSC::ScriptFetchParameters::Type rootType)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    Vector<JSC::CyclicModuleRecord*, 8> modules;
    HashSet<JSC::CyclicModuleRecord*> visited;
    const auto visitRecord = [&](JSC::AbstractModuleRecord* record) {
        auto* module = dynamicDowncast<JSC::CyclicModuleRecord>(record);
        if (module && module->status() == JSC::CyclicModuleRecord::Status::New && visited.add(module).isNewEntry)
            modules.append(module);
    };
    const auto isRunningOrVisit = [&](const JSC::Identifier& key, JSC::ScriptFetchParameters::Type type) {
        auto* entry = loader->getRegisteredMayBeNull(key, type);
        if (!entry)
            return false;
        if (!entry->record())
            return Bun::isRunningAsCommonJS(globalObject, loader, key);
        visitRecord(entry->record());
        return false;
    };

    bool isRunning = isRunningOrVisit(rootKey, rootType);
    RETURN_IF_EXCEPTION(scope, false);
    while (!isRunning && !modules.isEmpty()) {
        auto* module = modules.takeLast();
        for (const auto& request : module->requestedModules()) {
            JSC::ModuleMapKey mapKey { request.m_specifier.impl(), request.type() };
            if (auto loaded = module->loadedModules().find(mapKey); loaded != module->loadedModules().end()) {
                visitRecord(loaded->value.m_module.get());
                continue;
            }
            auto* resolved = module->resolvedRequests().get(mapKey);
            if (!resolved)
                continue;
            isRunning = isRunningOrVisit(JSC::Identifier::fromUid(vm, resolved), request.type());
            RETURN_IF_EXCEPTION(scope, false);
            if (isRunning)
                break;
        }
    }
    return isRunning;
}

static bool canEvaluateGraphSynchronously(Zig::GlobalObject* globalObject, JSC::JSModuleLoader* loader, JSC::AbstractModuleRecord* root)
{
    auto scope = DECLARE_THROW_SCOPE(JSC::getVM(globalObject));
    using Status = JSC::CyclicModuleRecord::Status;
    Vector<JSC::AbstractModuleRecord*, 8> modules { root };
    HashSet<JSC::AbstractModuleRecord*> visited;
    while (!modules.isEmpty()) {
        auto* record = modules.takeLast();
        if (!visited.add(record).isNewEntry)
            continue;
        auto* module = dynamicDowncast<JSC::CyclicModuleRecord>(record);
        if (!module) {
            bool isRunning = Bun::isRunningAsCommonJS(globalObject, loader, record->moduleKey());
            RETURN_IF_EXCEPTION(scope, false);
            if (isRunning)
                return false;
            continue;
        }
        if (module->status() == Status::Evaluated)
            continue;
        if ((module->status() != Status::Unlinked && module->status() != Status::Linked) || module->hasTLA())
            return false;
        for (const auto& request : module->requestedModules()) {
            if (request.m_phase != JSC::ModulePhase::Source)
                modules.append(JSC::JSModuleLoader::getImportedModule(module, request));
        }
    }
    return true;
}

static JSC::JSPromise* finishLoadOfModule(Zig::GlobalObject* globalObject, JSC::JSModuleLoader* loader, JSC::AbstractModuleRecord* record)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    using Status = JSC::CyclicModuleRecord::Status;
    auto* module = dynamicDowncast<JSC::CyclicModuleRecord>(record);
    if (!module || (module->status() != Status::New && module->status() != Status::Unlinked && module->status() != Status::Linked))
        return nullptr;
    bool leadsBack = leadsToRunningCommonJSFile(globalObject, loader, module->moduleKey(), module->moduleType());
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (leadsBack)
        return nullptr;

    JSC::VM::SynchronousModuleQueueScope queue(vm);
    JSC::JSPromise* loading = loader->loadRequestedModules(globalObject, record, nullptr);
    RETURN_IF_EXCEPTION(scope, nullptr);
    JSC::JSModuleLoader::drainSynchronousModuleQueue(globalObject);
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (loading->status() == JSC::JSPromise::Status::Rejected)
        return loading;
    if (loading->status() == JSC::JSPromise::Status::Pending)
        return nullptr;
    bool canEvaluate = canEvaluateGraphSynchronously(globalObject, loader, record);
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (!canEvaluate)
        return nullptr;

    record->link(globalObject, nullptr);
    RETURN_IF_EXCEPTION(scope, nullptr);
    JSC::JSPromise* evaluating = record->evaluate(globalObject);
    RETURN_IF_EXCEPTION(scope, nullptr);
    JSC::JSModuleLoader::drainSynchronousModuleQueue(globalObject);
    RETURN_IF_EXCEPTION(scope, nullptr);
    return evaluating;
}

JSC_DEFINE_HOST_FUNCTION(functionEsmNamespaceForCjs, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue keyValue = callFrame->argument(0);
    if (!keyValue.isString())
        return JSValue::encode(jsUndefined());
    auto key = JSC::Identifier::fromString(vm, asString(keyValue)->value(globalObject));
    RETURN_IF_EXCEPTION(scope, {});
    auto* entry = globalObject->moduleLoader()->registryEntry(key);
    if (!entry || !isModuleEvaluated(entry->record()))
        return JSValue::encode(jsUndefined());
    auto* ns = entry->record()->getModuleNamespace(globalObject, false);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(ns);
}

JSC_DEFINE_HOST_FUNCTION(functionEsmRegistryHasEvaluated, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue keyValue = callFrame->argument(0);
    if (!keyValue.isString())
        return JSValue::encode(jsBoolean(false));
    auto key = JSC::Identifier::fromString(vm, asString(keyValue)->value(globalObject));
    RETURN_IF_EXCEPTION(scope, {});
    auto* entry = globalObject->moduleLoader()->registryEntry(key);
    return JSValue::encode(jsBoolean(entry && isModuleEvaluated(entry->record())));
}

JSC_DEFINE_HOST_FUNCTION(functionEsmRegistryDelete, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue keyValue = callFrame->argument(0);
    if (!keyValue.isString())
        return JSValue::encode(jsBoolean(false));
    auto key = JSC::Identifier::fromString(vm, asString(keyValue)->value(globalObject));
    RETURN_IF_EXCEPTION(scope, {});
    auto* loader = globalObject->moduleLoader();
    auto* entry = loader->registryEntry(key);
    if (!entry || !isModuleEvaluated(entry->record()))
        return JSValue::encode(jsBoolean(false));
    return JSValue::encode(jsBoolean(loader->removeEntry(key)));
}

JSC_DEFINE_HOST_FUNCTION(functionEsmRegistryEvaluatedKeys, (JSC::JSGlobalObject * globalObject, JSC::CallFrame*))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::MarkedArgumentBuffer keys;
    for (auto& [key, entry] : globalObject->moduleLoader()->moduleMap()) {
        if (!key.first || !entry || !isModuleEvaluated(entry->record()))
            continue;
        keys.append(jsString(vm, String { key.first }));
    }
    if (keys.hasOverflowed()) [[unlikely]] {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }
    auto* array = JSC::constructArray(globalObject, static_cast<JSC::ArrayAllocationProfile*>(nullptr), keys);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(array);
}

JSC_DEFINE_HOST_FUNCTION(functionEsmLoadSync, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callFrame))
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue keyValue = callFrame->argument(0);
    auto keyString = keyValue.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    auto key = JSC::Identifier::fromString(vm, keyString);

    auto* loader = globalObject->moduleLoader();
    bool entryExistedBefore = false;
    if (auto* entry = loader->registryEntry(key)) {
        entryExistedBefore = true;
        if (isModuleEvaluated(entry->record())) {
            auto* ns = entry->record()->getModuleNamespace(globalObject, false);
            RETURN_IF_EXCEPTION(scope, {});
            return JSValue::encode(ns);
        }
    }

    JSPromise* promise = loader->loadModuleSync(globalObject, key, nullptr, nullptr);
    RETURN_IF_EXCEPTION(scope, {});

    bool runsCodeToFetch = globalObject->onLoadPlugins.hasVirtualModules() || !globalObject->onLoadPlugins.isEmpty();
    if (promise->status() == JSPromise::Status::Pending && entryExistedBefore && !runsCodeToFetch) {
        if (auto* entry = loader->registryEntry(key)) {
            JSPromise* finished = finishLoadOfModule(globalObject, loader, entry->record());
            RETURN_IF_EXCEPTION(scope, {});
            if (finished) {
                promise->markAsHandled();
                promise = finished;
            }
        }
    }

    switch (promise->status()) {
    case JSPromise::Status::Fulfilled:
        break;
    case JSPromise::Status::Rejected: {
        promise->markAsHandled();
        JSValue error = promise->result();
        scope.throwException(globalObject, error);
        return {};
    }
    case JSPromise::Status::Pending: {
        promise->markAsHandled();
        // The load promise stays Pending when this module shares an SCC with an
        // outer module that is still Evaluating (e.g. ESM entry → CJS shim →
        // require(esm) → imports something the entry already loaded). For a
        // non-TLA record whose status is exactly Evaluating, the body already
        // ran synchronously; only the status flip waits on the SCC root. Treat
        // that as success — the namespace is fully populated.
        //
        // Explicitly exclude EvaluatingAsync: a record reaches that state when
        // it OR any dependency has top-level await, in which case bindings can
        // still be in TDZ and we must throw the "async module" error instead
        // of returning a half-initialized namespace.
        if (auto* entry = loader->registryEntry(key)) {
            if (auto* cyclic = dynamicDowncast<JSC::CyclicModuleRecord>(entry->record())) {
                auto status = cyclic->status();
                if ((status == JSC::CyclicModuleRecord::Status::Evaluating || status == JSC::CyclicModuleRecord::Status::Evaluated) && !cyclic->hasTLA() && !cyclic->evaluationError())
                    break;
            }
        }
        // Only drop the entry we created. If the entry already existed (an
        // outer import() is mid-load, or the module is EvaluatingAsync from a
        // prior import), removing it would force a second evaluation and a
        // second namespace object once that outer load completes.
        if (!entryExistedBefore)
            loader->removeEntry(key);
        auto* error = createTypeError(globalObject, makeString("require() async module \""_s, keyString, "\" is unsupported. use \"await import()\" instead."_s));
        error->putDirect(vm, JSC::Identifier::fromString(vm, "code"_s), JSC::jsString(vm, WTF::String("ERR_REQUIRE_ASYNC_MODULE"_s)), 0);
        scope.throwException(globalObject, error);
        return {};
    }
    }

    auto* entry = loader->registryEntry(key);
    if (!entry || !entry->record()) [[unlikely]]
        return throwVMTypeError(globalObject, scope, makeString("require() failed to evaluate module \""_s, keyString, "\". This is an internal consistentency error."_s));

    // The loadModule promise resolved, so the entire graph linked + evaluated
    // synchronously. We deliberately do NOT gate on CyclicModuleRecord::status()
    // here: when require(esm) is called from inside an outer ESM graph that is
    // itself mid-evaluation (a CJS shim imported by an ESM entry), the inner
    // record's body has already run but its status only flips to Evaluated once
    // the SCC root (the outer module we're currently inside) settles. Returning
    // the namespace in that state matches the old loader's behaviour and Node's
    // require(esm) cycle semantics. evaluationError() still surfaces a real
    // throw from the module body.
    auto* record = entry->record();
    if (auto* cyclic = dynamicDowncast<JSC::CyclicModuleRecord>(record)) {
        if (JSValue err = cyclic->evaluationError()) {
            scope.throwException(globalObject, err);
            return {};
        }
    }

    auto* ns = record->getModuleNamespace(globalObject, false);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(ns);
}

extern "C" void* Zig__GlobalObject__getModuleRegistryMap(JSC::JSGlobalObject*)
{
    // The JSC module loader registry is no longer a JS Map; snapshot/restore
    // is no longer supported. The only Zig declaration of this symbol has no
    // callers, so this is dead code kept for ABI compatibility.
    return nullptr;
}

extern "C" bool Zig__GlobalObject__resetModuleRegistryMap(JSC::JSGlobalObject*, void*)
{
    // See Zig__GlobalObject__getModuleRegistryMap above.
    return false;
}

#define WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ConstructorName)                                                                                                            \
    JSValue ConstructorName##ConstructorCallback(VM& vm, JSObject* lexicalGlobalObject)                                                                                  \
    {                                                                                                                                                                    \
        return WebCore::JS##ConstructorName::getConstructor(vm, uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject));                                              \
    }                                                                                                                                                                    \
    JSC_DEFINE_CUSTOM_GETTER(ConstructorName##_getter,                                                                                                                   \
        (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,                                                                                       \
            JSC::PropertyName))                                                                                                                                          \
    {                                                                                                                                                                    \
        return JSC::JSValue::encode(WebCore::JS##ConstructorName::getConstructor(lexicalGlobalObject->vm(), uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject))); \
    }

String GlobalObject::defaultAgentClusterID()
{
    return makeString(WebCore::Process::identifier().toUInt64(), "-default"_s);
}

String GlobalObject::agentClusterID() const
{
    // TODO: workers
    // if (is<SharedWorkerGlobalScope>(scriptExecutionContext()))
    //     return makeString(WProcess::identifier().toUInt64(), "-sharedworker");
    return defaultAgentClusterID();
}

extern "C" bool isBunTest;

namespace Zig {

using namespace WebCore;

JSGlobalObject* GlobalObject::deriveShadowRealmGlobalObject(JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    // Same reasoning as Zig__GlobalObject__createForTestIsolation: keep the
    // concurrent marker from walking the new global while finishCreation/init
    // is still populating it.
    JSC::DeferGC deferGC(vm);
    Zig::GlobalObject* shadow = Zig::GlobalObject::create(
        vm,
        Zig::GlobalObject::createStructure(vm),
        ScriptExecutionContext::generateIdentifier());
    shadow->setConsole(shadow);

    return shadow;
}

extern "C" int Bun__VM__scriptExecutionStatus(void*);
JSC::ScriptExecutionStatus Zig::GlobalObject::scriptExecutionStatus(JSC::JSGlobalObject* globalObject, JSC::JSObject*)
{
    // A finished file's realm is stopped while the VM runs on, as a detached document's is.
    if (Bun::isRetiredTestIsolationRealm(globalObject))
        return JSC::ScriptExecutionStatus::Stopped;
    switch (Bun__VM__scriptExecutionStatus(uncheckedDowncast<Zig::GlobalObject>(globalObject)->bunVM())) {
    case 0:
        return JSC::ScriptExecutionStatus::Running;
    case 1:
        return JSC::ScriptExecutionStatus::Suspended;
    case 2:
        return JSC::ScriptExecutionStatus::Stopped;
    default: {
        RELEASE_ASSERT_NOT_REACHED();
    }
    }
}

void unsafeEvalNoop(JSGlobalObject*, const WTF::String&) {}

const JSC::GlobalObjectMethodTable& GlobalObject::globalObjectMethodTable()
{
    static const JSC::GlobalObjectMethodTable table = {
        &supportsRichSourceInfo,
        &shouldInterruptScript,
        &javaScriptRuntimeFlags,
        nullptr, // &shouldInterruptScriptBeforeTimeout,
        nullptr, // moduleTypeIsAllowed
        &moduleLoaderImportModule, // moduleLoaderImportModule
        &moduleLoaderResolve, // moduleLoaderResolve
        &moduleLoaderFetch, // moduleLoaderFetch
        &moduleLoaderCreateImportMetaProperties, // moduleLoaderCreateImportMetaProperties
        &moduleLoaderEvaluate, // moduleLoaderEvaluate
        &promiseRejectionTracker, // promiseRejectionTracker
        &reportUncaughtExceptionAtEventLoop,
        &currentScriptExecutionOwner,
        &scriptExecutionStatus,
        &unsafeEvalNoop, // reportViolationForUnsafeEval
        nullptr, // defaultLanguage
        &compileStreaming,
        &instantiateStreaming,
        &deriveShadowRealmGlobalObject,
        &codeForEval, // codeForEval
        &canCompileStrings, // canCompileStrings
        &trustedScriptStructure, // trustedScriptStructure
#if USE(BUN_JSC_ADDITIONS)
        nullptr, // requireBuiltinModule
        nullptr, // nativeBinding
#if ENABLE(AOT)
        &Bun::compiledModuleHost, // moduleHost
#else
        nullptr, // moduleHost
#endif
        nullptr, // moduleLoaderModuleSource
#endif
    };
    return table;
}

const JSC::GlobalObjectMethodTable& EvalGlobalObject::globalObjectMethodTable()
{
    static const JSC::GlobalObjectMethodTable table = {
        &supportsRichSourceInfo,
        &shouldInterruptScript,
        &javaScriptRuntimeFlags,
        nullptr, // &shouldInterruptScriptBeforeTimeout,
        nullptr, // moduleTypeIsAllowed
        &moduleLoaderImportModule, // moduleLoaderImportModule
        &moduleLoaderResolve, // moduleLoaderResolve
        &moduleLoaderFetch, // moduleLoaderFetch
        &moduleLoaderCreateImportMetaProperties, // moduleLoaderCreateImportMetaProperties
        &moduleLoaderEvaluate, // moduleLoaderEvaluate
        &promiseRejectionTracker, // promiseRejectionTracker
        &reportUncaughtExceptionAtEventLoop,
        &currentScriptExecutionOwner,
        &scriptExecutionStatus,
        &unsafeEvalNoop, // reportViolationForUnsafeEval
        nullptr, // defaultLanguage
        &compileStreaming,
        &instantiateStreaming,
        &deriveShadowRealmGlobalObject,
        &codeForEval, // codeForEval
        &canCompileStrings, // canCompileStrings
        &trustedScriptStructure, // trustedScriptStructure
    };
    return table;
}

GlobalObject::GlobalObject(JSC::VM& vm, JSC::Structure* structure, const JSC::GlobalObjectMethodTable* methodTable)
    : Base(vm, structure, methodTable)
    , m_bunVM(Bun__getVM())
    , m_constructors(makeUnique<WebCore::DOMConstructors>())
    , m_world(static_cast<JSVMClientData*>(vm.clientData)->normalWorld())
    , m_worldIsNormal(true)
    , m_builtinInternalFunctions(makeUnique<WebCore::JSBuiltinInternalFunctions>(vm))
    , m_scriptExecutionContext(new WebCore::ScriptExecutionContext(&vm, this))
    , globalEventScope(adoptRef(*new Bun::WorkerGlobalScope(m_scriptExecutionContext)))
{
    // m_scriptExecutionContext = globalEventScope.m_context;
    mockModule = Bun::JSMockModule::create(this);
    globalEventScope->m_context = m_scriptExecutionContext;
}

GlobalObject::GlobalObject(JSC::VM& vm, JSC::Structure* structure, WebCore::ScriptExecutionContextIdentifier contextId, const JSC::GlobalObjectMethodTable* methodTable)
    : Base(vm, structure, methodTable)
    , m_bunVM(Bun__getVM())
    , m_constructors(makeUnique<WebCore::DOMConstructors>())
    , m_world(static_cast<JSVMClientData*>(vm.clientData)->normalWorld())
    , m_worldIsNormal(true)
    , m_builtinInternalFunctions(makeUnique<WebCore::JSBuiltinInternalFunctions>(vm))
    , m_scriptExecutionContext(new WebCore::ScriptExecutionContext(&vm, this, contextId))
    , globalEventScope(adoptRef(*new Bun::WorkerGlobalScope(m_scriptExecutionContext)))
{
    // m_scriptExecutionContext = globalEventScope.m_context;
    mockModule = Bun::JSMockModule::create(this);
    globalEventScope->m_context = m_scriptExecutionContext;
}

GlobalObject::~GlobalObject()
{
    // Break the Performance <-> PerformanceObserver reference cycle before the
    // ScriptExecutionContext is torn down. Performance holds RefPtr<PerformanceObserver>
    // in its registered-observer list and each PerformanceObserver holds RefPtr<Performance>,
    // so neither is released unless the cycle is explicitly broken. WebKit does this from
    // WorkerGlobalScope / LocalDOMWindow on removeAllEventListeners(); Bun has no equivalent
    // hook, so this is the last point where the context is still fully alive. Doing it in
    // Performance::contextDestroyed() instead is too late: dropping the last observer ref
    // there cascades into ~ContextDestructionObserver() unregistering from the context while
    // the context is already iterating observers in its own destructor.
    if (m_performance)
        m_performance->removeAllObservers();

    if (auto* ctx = scriptExecutionContext()) {
        ctx->removeFromContextsMap();
        ctx->deref();
    }
}

void GlobalObject::destroy(JSCell* cell)
{
    static_cast<GlobalObject*>(cell)->GlobalObject::~GlobalObject();
}

WebCore::ScriptExecutionContext* GlobalObject::scriptExecutionContext() const
{
    return m_scriptExecutionContext;
}

void GlobalObject::reportUncaughtExceptionAtEventLoop(JSGlobalObject* globalObject,
    JSC::Exception* exception)
{
    Bun__reportUnhandledError(globalObject, JSValue::encode(JSValue(exception)));
}

extern "C" void Bun__handleHandledPromise(Zig::GlobalObject* JSGlobalObject, JSC::JSPromise* promise);

void GlobalObject::promiseRejectionTracker(JSGlobalObject* obj, JSC::JSPromise* promise,
    JSC::JSPromiseRejectionOperation operation)
{
    // Zig__GlobalObject__promiseRejectionTracker(
    //     obj, prom, reject == JSC::JSPromiseRejectionOperation::Reject ? 0 : 1);

    // Do this in C++ for now. Route ShadowRealm/non-default realms through the
    // host defaultGlobalObject so unhandledRejection and GC cleanup run on the
    // shared event loop.
    auto* globalObj = defaultGlobalObject();

    switch (operation) {
    case JSPromiseRejectionOperation::Reject:
        globalObj->m_aboutToBeNotifiedRejectedPromises.append(obj->vm(), globalObj, promise);
        break;
    case JSPromiseRejectionOperation::Handle:
        if (globalObj->m_aboutToBeNotifiedRejectedPromises.remove(globalObj, promise))
            break;
        // handleRejectedPromises() drains the list into a local buffer before
        // running any handler. A handler may .catch() a later still-queued
        // promise; that promise is no longer in m_aboutToBeNotifiedRejectedPromises
        // but has not yet had 'unhandledRejection' fired, so it must not get
        // 'rejectionHandled'. Check every in-flight tail (handlers can re-enter
        // handleRejectedPromises(), so there may be more than one).
        for (auto* inflight = globalObj->m_rejectedPromisesBeingProcessed; inflight; inflight = inflight->outer) {
            const size_t n = inflight->buffer->size();
            if (inflight->pendingSet.has_value()) {
                if (inflight->pendingSet->contains(promise))
                    return;
            } else if (n > inflight->index && n - inflight->index > 32) {
                auto& set = inflight->pendingSet.emplace();
                set.reserveInitialCapacity(n - inflight->index);
                for (size_t i = inflight->index; i < n; ++i) {
                    set.add(static_cast<JSC::JSPromise*>(inflight->buffer->at(i).asCell()));
                }
                if (set.contains(promise))
                    return;
            } else {
                for (size_t i = inflight->index; i < n; ++i) {
                    if (inflight->buffer->at(i).asCell() == promise)
                        return;
                }
            }
        }
        // The promise rejection has already been notified, now we need to queue it for the rejectionHandled event
        Bun__handleHandledPromise(globalObj, promise);
        break;
    }
}

void GlobalObject::setConsole(void* console)
{
    this->setConsoleClient(new Bun::ConsoleObject(console));
}

JSC_DEFINE_CUSTOM_GETTER(errorConstructorPrepareStackTraceGetter,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    if (thisObject->m_errorConstructorPrepareStackTraceValue) {
        return JSValue::encode(thisObject->m_errorConstructorPrepareStackTraceValue.get());
    }

    return JSValue::encode(thisObject->m_errorConstructorPrepareStackTraceInternalValue.get(thisObject));
}

JSC_DEFINE_CUSTOM_SETTER(errorConstructorPrepareStackTraceSetter,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::EncodedJSValue encodedValue, JSC::PropertyName property))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    JSValue value = JSValue::decode(encodedValue);
    if (value == thisObject->m_errorConstructorPrepareStackTraceInternalValue.get(thisObject)) {
        thisObject->m_errorConstructorPrepareStackTraceValue.clear();
    } else {
        thisObject->m_errorConstructorPrepareStackTraceValue.set(vm, thisObject, value);
    }

    return true;
}

#pragma mark - Globals

JSC_DEFINE_CUSTOM_GETTER(globalOnMessage,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    auto* thisObject = dynamicDowncast<Zig::GlobalObject>(JSValue::decode(thisValue));
    if (!thisObject) {
        thisObject = dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject);
        if (!thisObject)
            return JSValue::encode(JSC::jsUndefined());
    }
    return JSValue::encode(eventHandlerAttribute(thisObject->eventTarget(), eventNames().messageEvent, thisObject->world()));
}

JSC_DEFINE_CUSTOM_GETTER(globalOnError,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    auto* thisObject = dynamicDowncast<Zig::GlobalObject>(JSValue::decode(thisValue));
    if (!thisObject) {
        thisObject = dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject);
        if (!thisObject)
            return JSValue::encode(JSC::jsUndefined());
    }
    return JSValue::encode(eventHandlerAttribute(thisObject->eventTarget(), eventNames().errorEvent, thisObject->world()));
}

JSC_DEFINE_CUSTOM_SETTER(setGlobalOnMessage,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::EncodedJSValue encodedValue, JSC::PropertyName property))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    JSValue value = JSValue::decode(encodedValue);
    auto* thisObject = dynamicDowncast<Zig::GlobalObject>(JSValue::decode(thisValue));
    if (!thisObject) {
        thisObject = dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject);
        if (!thisObject)
            thisObject = defaultGlobalObject(lexicalGlobalObject);
        if (!thisObject)
            return false;
    }
    setEventHandlerAttribute<JSEventListener>(thisObject->eventTarget(), eventNames().messageEvent, value, *thisObject);
    vm.writeBarrier(thisObject, value);
    ensureStillAliveHere(value);
    return true;
}

JSC_DEFINE_CUSTOM_SETTER(setGlobalOnError,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::EncodedJSValue encodedValue, JSC::PropertyName property))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    JSValue value = JSValue::decode(encodedValue);
    auto* thisObject = dynamicDowncast<Zig::GlobalObject>(JSValue::decode(thisValue));
    if (!thisObject) {
        thisObject = dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject);
        if (!thisObject)
            thisObject = defaultGlobalObject(lexicalGlobalObject);
        if (!thisObject)
            return false;
    }
    setEventHandlerAttribute<JSEventListener>(thisObject->eventTarget(), eventNames().errorEvent, value, *thisObject);
    vm.writeBarrier(thisObject, value);
    ensureStillAliveHere(value);
    return true;
}

JSC_DEFINE_HOST_FUNCTION(navigatorUserAgentGetter, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame*))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    return JSValue::encode(JSC::jsString(vm, WTF::String::fromUTF8(Bun__userAgent)));
}

JSC_DEFINE_HOST_FUNCTION(navigatorPlatformGetter, (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame*))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
#if OS(DARWIN)
    return JSValue::encode(JSC::jsString(vm, String("MacIntel"_s)));
#elif OS(WINDOWS)
    return JSValue::encode(JSC::jsString(vm, String("Win32"_s)));
#elif OS(LINUX)
    return JSValue::encode(JSC::jsString(vm, String("Linux x86_64"_s)));
#else
    return JSValue::encode(JSC::jsEmptyString(vm));
#endif
}

JSC_DEFINE_HOST_FUNCTION(navigatorHardwareConcurrencyGetter, (JSC::JSGlobalObject*, JSC::CallFrame*))
{
    return JSValue::encode(JSC::jsNumber(Bun::getAvailableProcessorCount()));
}

WebCore::EventTarget& GlobalObject::eventTarget()
{
    return globalEventScope;
}

JSC_DEFINE_CUSTOM_GETTER(functionLazyLoadStreamPrototypeMap_getter,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    return JSC::JSValue::encode(
        thisObject->readableStreamNativeMap());
}

JSC_DEFINE_CUSTOM_GETTER(JSBuffer_getter,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    return JSC::JSValue::encode(uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject)->JSBufferConstructor());
}

// This macro defines the getter needed for ZigGlobalObject.lut.h
// "<ClassName>ConstructorCallback" is a PropertyCallback
// it also defines "<ClassName>_getter" which is the getter for a JSC::CustomGetterSetter
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(AbortController);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(AbortSignal);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(BroadcastChannel);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ByteLengthQueuingStrategy)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(CloseEvent);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(CompressionStream);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(CountQueuingStrategy)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(CryptoKey);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(CustomEvent);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(DecompressionStream);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(DOMException);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(DOMFormData);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(DOMURL);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ErrorEvent);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(Event);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(EventTarget);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(FetchHeaders);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(MessageChannel);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(MessageEvent);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(MessagePort);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(Performance);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceEntry);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceMark);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceMeasure);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceObserver);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceObserverEntryList)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceResourceTiming)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceServerTiming)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(PerformanceTiming)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableByteStreamController)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableStream)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableStreamBYOBReader)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableStreamBYOBRequest)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableStreamDefaultController)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(ReadableStreamDefaultReader)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(SubtleCrypto);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(TextEncoder);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(TextEncoderStream);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(TextDecoderStream);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(TransformStream)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(TransformStreamDefaultController)
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(URLPattern);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(URLSearchParams);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(WebSocket);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(Worker);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(WritableStream);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(WritableStreamDefaultController);
WEBCORE_GENERATED_CONSTRUCTOR_GETTER(WritableStreamDefaultWriter);

JSC_DEFINE_HOST_FUNCTION(functionGetSelf,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return JSValue::encode(globalObject->globalThis());
}

JSC_DEFINE_HOST_FUNCTION(functionSetSelf,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSValue value = callFrame->argument(0);
    // Chrome DevTools:
    //   > Object.getOwnPropertyDescriptor(globalThis, "self")
    //   < {enumerable: true, configurable: true, get: ƒ, set: ƒ}
    //   > globalThis.self = 123
    //   < 123
    //   > Object.getOwnPropertyDescriptor(globalThis, "self")
    //   < {value: 123, writable: true, enumerable: true, configurable: true}
    globalObject->putDirect(vm, WebCore::builtinNames(vm).selfPublicName(), value, 0);
    return JSValue::encode(value);
}

JSC_DEFINE_HOST_FUNCTION(functionQueueMicrotask,
    (JSC::JSGlobalObject * lexicalGlobalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSValue callback = callFrame->argument(0);
    V::validateFunction(scope, lexicalGlobalObject, callback, "callback"_s);
    RETURN_IF_EXCEPTION(scope, {});

    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);
    JSC::JSValue asyncContext = globalObject->m_asyncContextData.get()->getInternalField(0);
#if ASSERT_ENABLED
    ASSERT_WITH_MESSAGE(!callback.isEmpty(), "Invalid microtask callback");
#endif

    if (asyncContext.isEmpty()) {
        asyncContext = JSC::jsUndefined();
    }

    // BunPerformMicrotaskJob: callback, asyncContext
    JSC::QueuedTask task { nullptr, JSC::InternalMicrotask::BunPerformMicrotaskJob, 0, globalObject, callback, asyncContext };
    globalObject->vm().queueMicrotask(WTF::move(task));

    return JSC::JSValue::encode(JSC::jsUndefined());
}

using MicrotaskCallback = void (*)(void*);

JSC_DEFINE_HOST_FUNCTION(functionNativeMicrotaskTrampoline,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    // Do not use JSCell* here because the GC will try to visit it.
    double cellPtr = callFrame->uncheckedArgument(0).asNumber();
    double callbackPtr = callFrame->uncheckedArgument(1).asNumber();

    void* cell = reinterpret_cast<void*>(std::bit_cast<uintptr_t>(cellPtr));
    auto* callback = reinterpret_cast<MicrotaskCallback>(std::bit_cast<uintptr_t>(callbackPtr));
    callback(cell);
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(functionBTOA,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto throwScope = DECLARE_THROW_SCOPE(globalObject->vm());

    if (callFrame->argumentCount() == 0) {
        JSC::throwTypeError(globalObject, throwScope, "btoa requires 1 argument (a string)"_s);
        return {};
    }

    JSValue arg0 = callFrame->uncheckedArgument(0);
    WTF::String encodedString = arg0.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(throwScope, JSC::JSValue::encode(JSC::JSValue {}));

    if (encodedString.isEmpty()) {
        return JSC::JSValue::encode(JSC::jsEmptyString(vm));
    }

    if (!encodedString.containsOnlyLatin1()) {
        throwException(globalObject, throwScope, createDOMException(globalObject, InvalidCharacterError));
        return {};
    }

    // Reminder: btoa() is for Byte Strings
    // Specifically: latin1 byte strings
    // That means even though this looks like the wrong thing to do,
    // we should be converting to latin1, not utf8.
    if (!encodedString.is8Bit()) {
        std::span<Latin1Character> ptr;
        unsigned length = encodedString.length();
        auto dest = WTF::String::tryCreateUninitialized(length, ptr);
        if (dest.isNull()) [[unlikely]] {
            throwOutOfMemoryError(globalObject, throwScope);
            return {};
        }
        WTF::StringImpl::copyCharacters(ptr, encodedString.span16());
        encodedString = WTF::move(dest);
    }

    unsigned length = encodedString.length();
    RELEASE_AND_RETURN(
        throwScope,
        Bun__encoding__toString(
            byteCast<uint8_t>(encodedString.span8().data()),
            length,
            globalObject,
            static_cast<uint8_t>(WebCore::BufferEncodingType::base64)));
}

JSC_DEFINE_HOST_FUNCTION(functionATOB,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto throwScope = DECLARE_THROW_SCOPE(globalObject->vm());

    if (callFrame->argumentCount() == 0) {
        JSC::throwTypeError(globalObject, throwScope, "atob requires 1 argument (a string)"_s);
        return {};
    }

    WTF::String encodedString = callFrame->uncheckedArgument(0).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(throwScope, JSC::JSValue::encode(JSC::JSValue {}));

    auto result = Bun::Base64::atob(encodedString);
    if (result.hasException()) {
        throwException(globalObject, throwScope, createDOMException(*globalObject, result.releaseException()));
        return {};
    }

    RELEASE_AND_RETURN(throwScope, JSValue::encode(jsString(vm, result.releaseReturnValue())));
}

JSC_DEFINE_HOST_FUNCTION(functionReportError,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    switch (callFrame->argumentCount()) {
    case 0: {
        return JSC::JSValue::encode(JSC::jsUndefined());
    }
    default: {
        Bun__reportError(globalObject, JSC::JSValue::encode(callFrame->argument(0)));
    }
    }

    return JSC::JSValue::encode(JSC::jsUndefined());
}

extern "C" JSC::EncodedJSValue ArrayBuffer__fromSharedMemfd(int64_t fd, JSC::JSGlobalObject* globalObject, size_t byteOffset, size_t byteLength, size_t totalLength, JSC::JSType type)
{

// Windows doesn't have mmap
// This code should pretty much only be called on Linux.
#if !OS(WINDOWS)
    // Empty makes the caller fall back to the copying path, which throws for this length.
    if (byteLength > MAX_ARRAY_BUFFER_SIZE) [[unlikely]] {
        return JSC::JSValue::encode(JSC::JSValue {});
    }

    auto ptr = mmap(nullptr, totalLength, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);

    if (ptr == MAP_FAILED) {
        return JSC::JSValue::encode(JSC::JSValue {});
    }

    auto buffer = ArrayBuffer::createFromBytes({ reinterpret_cast<const uint8_t*>(reinterpret_cast<char*>(ptr) + byteOffset), byteLength }, createSharedTask<void(void*)>([ptr, totalLength](void* p) {
        munmap(ptr, totalLength);
    }));

    if (type == JSC::Uint8ArrayType) {
        auto uint8array = JSC::JSUint8Array::create(globalObject, globalObject->m_typedArrayUint8.get(globalObject), WTF::move(buffer), 0, byteLength);
        return JSValue::encode(uint8array);
    }

    if (type == JSC::ArrayBufferType) {

        Structure* structure = globalObject->arrayBufferStructure(JSC::ArrayBufferSharingMode::Default);

        if (!structure) [[unlikely]] {
            return JSC::JSValue::encode(JSC::JSValue {});
        }

        return JSValue::encode(JSC::JSArrayBuffer::create(globalObject->vm(), structure, WTF::move(buffer)));
    } else {
        RELEASE_ASSERT_NOT_REACHED();
    }
#else
    return JSC::JSValue::encode(JSC::JSValue {});
#endif
}

extern "C" JSC::EncodedJSValue Bun__createArrayBufferForCopy(JSC::JSGlobalObject* globalObject, const void* ptr, size_t len)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    auto arrayBuffer = JSC::ArrayBuffer::tryCreateUninitialized(len, 1);

    if (!arrayBuffer) [[unlikely]] {
        JSC::throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    if (len > 0)
        memcpy(arrayBuffer->data(), ptr, len);

    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSArrayBuffer::create(globalObject->vm(), globalObject->arrayBufferStructure(JSC::ArrayBufferSharingMode::Default), WTF::move(arrayBuffer))));
}

extern "C" JSC::EncodedJSValue Bun__allocUint8ArrayForCopy(JSC::JSGlobalObject* globalObject, size_t len, void** ptr)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());

    JSC::JSUint8Array* array = JSC::JSUint8Array::createUninitialized(globalObject, globalObject->m_typedArrayUint8.get(globalObject), len);
    RETURN_IF_EXCEPTION(scope, {});

    *ptr = array->vector();

    return JSValue::encode(array);
}

extern "C" JSC::EncodedJSValue Bun__allocArrayBufferForCopy(JSC::JSGlobalObject* lexicalGlobalObject, size_t len, void** ptr)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);

    auto* subclassStructure = globalObject->JSBufferSubclassStructure();
    auto buf = JSC::JSUint8Array::createUninitialized(lexicalGlobalObject, subclassStructure, len);
    RETURN_IF_EXCEPTION(scope, {});

    *ptr = buf->vector();

    return JSValue::encode(buf);
}

extern "C" JSC::EncodedJSValue Bun__createUint8ArrayForCopy(JSC::JSGlobalObject* globalObject, const void* ptr, size_t len, bool isBuffer)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto* subclassStructure = isBuffer ? static_cast<Zig::GlobalObject*>(globalObject)->JSBufferSubclassStructure() : globalObject->typedArrayStructureWithTypedArrayType<TypeUint8>();
    JSC::JSUint8Array* array = JSC::JSUint8Array::createUninitialized(globalObject, subclassStructure, len);
    RETURN_IF_EXCEPTION(scope, {});

    if (len > 0 && ptr != nullptr)
        memcpy(array->vector(), ptr, len);

    RELEASE_AND_RETURN(scope, JSValue::encode(array));
}

extern "C" JSC::EncodedJSValue Bun__makeArrayBufferWithBytesNoCopy(JSC::JSGlobalObject* globalObject, const void* ptr, size_t len, JSTypedArrayBytesDeallocator deallocator, void* deallocatorContext)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (Bun::rejectBytesNoCopyAboveArrayBufferLimit(globalObject, scope, ptr, len, deallocator, deallocatorContext)) [[unlikely]]
        return {};

    auto buffer = ArrayBuffer::createFromBytes({ static_cast<const uint8_t*>(ptr), len }, createSharedTask<void(void*)>([=](void* p) {
        if (deallocator) deallocator(p, deallocatorContext);
    }));

    JSArrayBuffer* jsBuffer = JSArrayBuffer::create(vm, globalObject->arrayBufferStructure(ArrayBufferSharingMode::Default), WTF::move(buffer));
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(jsBuffer);
}

extern "C" JSC::EncodedJSValue Bun__makeTypedArrayWithBytesNoCopy(JSC::JSGlobalObject* globalObject, TypedArrayType ty, const void* ptr, size_t len, JSTypedArrayBytesDeallocator deallocator, void* deallocatorContext)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (Bun::rejectBytesNoCopyAboveArrayBufferLimit(globalObject, scope, ptr, len, deallocator, deallocatorContext)) [[unlikely]]
        return {};

    auto buffer_ = ArrayBuffer::createFromBytes({ static_cast<const uint8_t*>(ptr), len }, createSharedTask<void(void*)>([=](void* p) {
        if (deallocator) deallocator(p, deallocatorContext);
    }));
    RefPtr<ArrayBuffer>&& buffer = WTF::move(buffer_);
    if (!buffer) {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    unsigned elementByteSize = elementSize(ty);
    size_t offset = 0;
    size_t length = len / elementByteSize;
    bool isResizableOrGrowableShared = buffer->isResizableOrGrowableShared();

    switch (ty) {
#define JSC_TYPED_ARRAY_FACTORY(type) \
    case Type##type:                  \
        RELEASE_AND_RETURN(scope, JSValue::encode(JS##type##Array::create(globalObject, globalObject->typedArrayStructure(Type##type, isResizableOrGrowableShared), WTF::move(buffer), offset, length)));
#undef JSC_TYPED_ARRAY_CHECK
        FOR_EACH_TYPED_ARRAY_TYPE_EXCLUDING_DATA_VIEW(JSC_TYPED_ARRAY_FACTORY)
#undef JSC_TYPED_ARRAY_FACTORY
    case NotTypedArray:
    case TypeDataView:
        ASSERT_NOT_REACHED();
    }

    return {};
}

extern "C" JSC::EncodedJSValue Bun__makeTypedArrayWithArrayBuffer(JSC::JSGlobalObject* globalObject, TypedArrayType ty, JSC::EncodedJSValue arrayBufferValue)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* jsArrayBuffer = dynamicDowncast<JSC::JSArrayBuffer>(JSC::JSValue::decode(arrayBufferValue));
    if (!jsArrayBuffer || !jsArrayBuffer->impl()) {
        throwTypeError(globalObject, scope, "Expected ArrayBuffer"_s);
        return {};
    }

    RefPtr<JSC::ArrayBuffer> buffer = jsArrayBuffer->impl();
    unsigned elementByteSize = elementSize(ty);
    size_t length = buffer->byteLength() / elementByteSize;
    bool isResizableOrGrowableShared = buffer->isResizableOrGrowableShared();

    switch (ty) {
#define JSC_TYPED_ARRAY_FACTORY(type) \
    case Type##type:                  \
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JS##type##Array::create(globalObject, globalObject->typedArrayStructure(Type##type, isResizableOrGrowableShared), WTF::move(buffer), 0, length)));
        FOR_EACH_TYPED_ARRAY_TYPE_EXCLUDING_DATA_VIEW(JSC_TYPED_ARRAY_FACTORY)
#undef JSC_TYPED_ARRAY_FACTORY
    case NotTypedArray:
    case TypeDataView:
        ASSERT_NOT_REACHED();
    }

    return {};
}

JSC_DECLARE_HOST_FUNCTION(functionCreateUninitializedArrayBuffer);
JSC_DEFINE_HOST_FUNCTION(functionCreateUninitializedArrayBuffer,
    (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    size_t len = static_cast<size_t>(JSC__JSValue__toInt64(JSC::JSValue::encode(callFrame->argument(0))));
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    auto arrayBuffer = JSC::ArrayBuffer::tryCreateUninitialized(len, 1);

    if (!arrayBuffer) [[unlikely]] {
        JSC::throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSArrayBuffer::create(globalObject->vm(), globalObject->arrayBufferStructure(JSC::ArrayBufferSharingMode::Default), WTF::move(arrayBuffer))));
}

static inline JSC::EncodedJSValue jsFunctionAddEventListenerBody(JSC::JSGlobalObject* lexicalGlobalObject, JSC::CallFrame* callFrame, Zig::GlobalObject* castedThis)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);
    UNUSED_PARAM(throwScope);
    UNUSED_PARAM(callFrame);
    auto& impl = castedThis->globalEventScope;
    if (callFrame->argumentCount() < 2) [[unlikely]]
        return throwVMError(lexicalGlobalObject, throwScope, createNotEnoughArgumentsError(lexicalGlobalObject));
    EnsureStillAliveScope argument0 = callFrame->uncheckedArgument(0);
    auto type = convert<IDLAtomStringAdaptor<IDLDOMString>>(*lexicalGlobalObject, argument0.value());
    RETURN_IF_EXCEPTION(throwScope, {});
    EnsureStillAliveScope argument1 = callFrame->uncheckedArgument(1);
    auto listener = convert<IDLNullable<IDLEventListener<JSEventListener>>>(*lexicalGlobalObject, argument1.value(), *castedThis, [](JSC::JSGlobalObject& lexicalGlobalObject, JSC::ThrowScope& scope) { throwArgumentMustBeObjectError(lexicalGlobalObject, scope, 1, "listener"_s, "EventTarget"_s, "addEventListener"_s); });
    RETURN_IF_EXCEPTION(throwScope, {});
    EnsureStillAliveScope argument2 = callFrame->argument(2);
    auto options = argument2.value().isUndefined() ? false : convert<IDLUnion<IDLDictionary<AddEventListenerOptions>, IDLBoolean>>(*lexicalGlobalObject, argument2.value());
    RETURN_IF_EXCEPTION(throwScope, {});
    auto result = JSValue::encode(WebCore::toJS<IDLUndefined>(*lexicalGlobalObject, throwScope, [&]() -> decltype(auto) { return impl->addEventListenerForBindings(WTF::move(type), WTF::move(listener), WTF::move(options)); }));
    RETURN_IF_EXCEPTION(throwScope, {});
    vm.writeBarrier(&static_cast<JSObject&>(*castedThis), argument1.value());
    return result;
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionAddEventListener, (JSGlobalObject * lexicalGlobalObject, CallFrame* callFrame))
{
    return jsFunctionAddEventListenerBody(lexicalGlobalObject, callFrame, dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject));
}

static inline JSC::EncodedJSValue jsFunctionRemoveEventListenerBody(JSC::JSGlobalObject* lexicalGlobalObject, JSC::CallFrame* callFrame, Zig::GlobalObject* castedThis)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);
    UNUSED_PARAM(throwScope);
    UNUSED_PARAM(callFrame);
    auto& impl = castedThis->globalEventScope;
    if (callFrame->argumentCount() < 2) [[unlikely]]
        return throwVMError(lexicalGlobalObject, throwScope, createNotEnoughArgumentsError(lexicalGlobalObject));
    EnsureStillAliveScope argument0 = callFrame->uncheckedArgument(0);
    auto type = convert<IDLAtomStringAdaptor<IDLDOMString>>(*lexicalGlobalObject, argument0.value());
    RETURN_IF_EXCEPTION(throwScope, {});
    EnsureStillAliveScope argument1 = callFrame->uncheckedArgument(1);
    auto listener = convert<IDLNullable<IDLEventListener<JSEventListener>>>(*lexicalGlobalObject, argument1.value(), *castedThis, [](JSC::JSGlobalObject& lexicalGlobalObject, JSC::ThrowScope& scope) { throwArgumentMustBeObjectError(lexicalGlobalObject, scope, 1, "listener"_s, "EventTarget"_s, "removeEventListener"_s); });
    RETURN_IF_EXCEPTION(throwScope, {});
    EnsureStillAliveScope argument2 = callFrame->argument(2);
    auto options = argument2.value().isUndefined() ? false : convert<IDLUnion<IDLDictionary<EventListenerOptions>, IDLBoolean>>(*lexicalGlobalObject, argument2.value());
    RETURN_IF_EXCEPTION(throwScope, {});
    auto result = JSValue::encode(WebCore::toJS<IDLUndefined>(*lexicalGlobalObject, throwScope, [&]() -> decltype(auto) { return impl->removeEventListenerForBindings(WTF::move(type), WTF::move(listener), WTF::move(options)); }));
    RETURN_IF_EXCEPTION(throwScope, {});
    vm.writeBarrier(&static_cast<JSObject&>(*castedThis), argument1.value());
    return result;
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionRemoveEventListener, (JSGlobalObject * lexicalGlobalObject, CallFrame* callFrame))
{
    return jsFunctionRemoveEventListenerBody(lexicalGlobalObject, callFrame, dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject));
}

static inline JSC::EncodedJSValue jsFunctionDispatchEventBody(JSC::JSGlobalObject* lexicalGlobalObject, JSC::CallFrame* callFrame, Zig::GlobalObject* castedThis)
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);
    UNUSED_PARAM(throwScope);
    UNUSED_PARAM(callFrame);
    auto& impl = castedThis->globalEventScope;
    if (callFrame->argumentCount() < 1) [[unlikely]]
        return throwVMError(lexicalGlobalObject, throwScope, createNotEnoughArgumentsError(lexicalGlobalObject));
    EnsureStillAliveScope argument0 = callFrame->uncheckedArgument(0);
    auto event = convert<IDLInterface<Event>>(*lexicalGlobalObject, argument0.value(), [](JSC::JSGlobalObject& lexicalGlobalObject, JSC::ThrowScope& scope) { throwArgumentTypeError(lexicalGlobalObject, scope, 0, "event"_s, "EventTarget"_s, "dispatchEvent"_s, "Event"_s); });
    RETURN_IF_EXCEPTION(throwScope, {});
    RELEASE_AND_RETURN(throwScope, JSValue::encode(WebCore::toJS<IDLBoolean>(*lexicalGlobalObject, throwScope, impl->dispatchEventForBindings(*event))));
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionDispatchEvent, (JSGlobalObject * lexicalGlobalObject, CallFrame* callFrame))
{
    return jsFunctionDispatchEventBody(lexicalGlobalObject, callFrame, dynamicDowncast<Zig::GlobalObject>(lexicalGlobalObject));
}

JSC_DEFINE_CUSTOM_GETTER(getterSubtleCrypto, (JSGlobalObject * lexicalGlobalObject, EncodedJSValue thisValue, PropertyName attributeName))
{
    // Node brand-checks the receiver: Crypto.prototype.subtle on anything but
    // the crypto global throws ERR_INVALID_THIS. Resolve through
    // defaultGlobalObject so vm-context lexical globals still find the singleton.
    auto* global = defaultGlobalObject(lexicalGlobalObject);
    if (JSValue::decode(thisValue) != global->cryptoObject()) [[unlikely]] {
        auto& vm = JSC::getVM(lexicalGlobalObject);
        auto scope = DECLARE_THROW_SCOPE(vm);
        return Bun::throwError(lexicalGlobalObject, scope, Bun::ErrorCode::ERR_INVALID_THIS, "Value of \"this\" must be of type Crypto"_s);
    }
    return JSValue::encode(global->subtleCrypto());
}

extern "C" JSC::EncodedJSValue ExpectMatcherUtils_createSigleton(JSC::JSGlobalObject* lexicalGlobalObject);

// Do nothing.
// This is consistent with Node.js
// This makes libraries polyfilling `globalThis.crypto.subtle` not throw.
JSC_DEFINE_CUSTOM_SETTER(setterSubtleCrypto,
    (JSC::JSGlobalObject*, JSC::EncodedJSValue,
        JSC::EncodedJSValue, JSC::PropertyName))
{
    return true;
}

JSC_DECLARE_HOST_FUNCTION(makeGetterTypeErrorForBuiltins);
JSC_DECLARE_HOST_FUNCTION(makeDOMExceptionForBuiltins);
JSC_DECLARE_HOST_FUNCTION(jsBunPeekPromiseStatus);
JSC_DECLARE_HOST_FUNCTION(jsBunPeekPromiseSettledValue);
JSC_DECLARE_HOST_FUNCTION(jsBunPokePromiseAsHandled);
JSC_DECLARE_HOST_FUNCTION(createWritableStreamFromInternal);
JSC_DECLARE_HOST_FUNCTION(getInternalWritableStream);
JSC_DECLARE_HOST_FUNCTION(isAbortSignal);

static inline JSC::JSPromise* peekPromiseArgument(CallFrame* callFrame)
{
    ASSERT(callFrame->argumentCount() == 1);
    JSValue arg = callFrame->uncheckedArgument(0);
    if (!arg.inherits<JSC::JSPromise>()) [[unlikely]]
        return nullptr;
    return static_cast<JSC::JSPromise*>(arg.asCell());
}

JSC_DEFINE_HOST_FUNCTION(jsBunPeekPromiseStatus, (JSGlobalObject*, CallFrame* callFrame))
{
    auto* promise = peekPromiseArgument(callFrame);
    if (!promise) [[unlikely]]
        return JSValue::encode(jsNumber(0));
    return JSValue::encode(jsNumber(static_cast<unsigned>(promise->status())));
}

JSC_DEFINE_HOST_FUNCTION(jsBunPeekPromiseSettledValue, (JSGlobalObject*, CallFrame* callFrame))
{
    auto* promise = peekPromiseArgument(callFrame);
    if (!promise || promise->status() == JSC::JSPromise::Status::Pending) [[unlikely]]
        return JSValue::encode(jsUndefined());
    return JSValue::encode(promise->result());
}

JSC_DEFINE_HOST_FUNCTION(jsBunPokePromiseAsHandled, (JSGlobalObject*, CallFrame* callFrame))
{
    if (auto* promise = peekPromiseArgument(callFrame))
        promise->markAsHandled();
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(makeGetterTypeErrorForBuiltins, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 2);
    VM& vm = globalObject->vm();
    DeferTermination deferScope(vm);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    auto interfaceName = callFrame->uncheckedArgument(0).getString(globalObject);
    scope.assertNoException();
    auto attributeName = callFrame->uncheckedArgument(1).getString(globalObject);
    scope.assertNoException();

    auto error = static_cast<ErrorInstance*>(createTypeError(globalObject, JSC::makeDOMAttributeGetterTypeErrorMessage(interfaceName, attributeName)));
    error->setNativeGetterTypeError();
    return JSValue::encode(error);
}

JSC_DEFINE_HOST_FUNCTION(makeDOMExceptionForBuiltins, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 2);

    auto& vm = JSC::getVM(globalObject);
    DeferTermination deferScope(vm);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    auto codeValue = callFrame->uncheckedArgument(0).getString(globalObject);
    scope.assertNoException();

    auto message = callFrame->uncheckedArgument(1).getString(globalObject);
    scope.assertNoException();

    ExceptionCode code { TypeError };
    if (codeValue == "AbortError"_s)
        code = AbortError;
    auto value = createDOMException(globalObject, code, message);

    EXCEPTION_ASSERT(!scope.exception() || vm.hasPendingTerminationException());

    return JSValue::encode(value);
}

JSC_DEFINE_HOST_FUNCTION(getInternalWritableStream, (JSGlobalObject*, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 1);

    auto* writableStream = dynamicDowncast<JSWritableStream>(callFrame->uncheckedArgument(0));
    if (!writableStream) [[unlikely]]
        return JSValue::encode(jsUndefined());
    return JSValue::encode(writableStream->wrapped().internalWritableStream());
}

JSC_DEFINE_HOST_FUNCTION(createWritableStreamFromInternal, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 1);
    ASSERT(callFrame->uncheckedArgument(0).isObject());

    auto* jsDOMGlobalObject = uncheckedDowncast<JSDOMGlobalObject>(globalObject);
    auto internalWritableStream = InternalWritableStream::fromObject(*jsDOMGlobalObject, *callFrame->uncheckedArgument(0).toObject(globalObject));
    return JSValue::encode(toJSNewlyCreated(globalObject, jsDOMGlobalObject, WritableStream::create(WTF::move(internalWritableStream))));
}

JSC_DEFINE_HOST_FUNCTION(addAbortAlgorithmToSignal, (JSGlobalObject * globalObject, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 2);

    auto& vm = JSC::getVM(globalObject);
    auto* abortSignal = dynamicDowncast<JSAbortSignal>(callFrame->uncheckedArgument(0));
    if (!abortSignal) [[unlikely]]
        return JSValue::encode(JSValue(JSC::JSValue::JSFalse));

    Ref<AbortAlgorithm> abortAlgorithm = JSAbortAlgorithm::create(vm, callFrame->uncheckedArgument(1).getObject());

    auto algorithmIdentifier = AbortSignal::addAbortAlgorithmToSignal(abortSignal->wrapped(), WTF::move(abortAlgorithm));
    return JSValue::encode(JSC::jsNumber(algorithmIdentifier));
}

JSC_DEFINE_HOST_FUNCTION(removeAbortAlgorithmFromSignal, (JSGlobalObject*, CallFrame* callFrame))
{
    ASSERT(callFrame);
    ASSERT(callFrame->argumentCount() == 2);

    auto* abortSignal = dynamicDowncast<JSAbortSignal>(callFrame->uncheckedArgument(0));
    if (!abortSignal) [[unlikely]]
        return JSValue::encode(JSValue(JSC::JSValue::JSFalse));

    AbortSignal::removeAbortAlgorithmFromSignal(abortSignal->wrapped(), callFrame->uncheckedArgument(1).asUInt32());
    return JSValue::encode(JSC::jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(isAbortSignal, (JSGlobalObject*, CallFrame* callFrame))
{
    ASSERT(callFrame->argumentCount() == 1);
    return JSValue::encode(jsBoolean(callFrame->uncheckedArgument(0).inherits<JSAbortSignal>()));
}

extern "C" JSC::EncodedJSValue Bun__Jest__createTestModuleObject(JSC::JSGlobalObject*);
extern "C" JSC::EncodedJSValue Bun__Jest__testModuleObject(Zig::GlobalObject* globalObject)
{
    return JSValue::encode(globalObject->lazyTestModuleObject());
}

extern "C" napi_env ZigGlobalObject__makeNapiEnvForFFI(Zig::GlobalObject* globalObject)
{
    return globalObject->makeNapiEnvForFFI();
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionPerformMicrotaskVariadic, (JSGlobalObject * globalObject, CallFrame* callframe))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    auto job = callframe->argument(0);
    if (!job || job.isUndefinedOrNull()) {
        return JSValue::encode(jsUndefined());
    }

    auto callData = JSC::getCallData(job);
    MarkedArgumentBuffer arguments;
    if (callData.type == CallData::Type::None) [[unlikely]] {
        return JSValue::encode(jsUndefined());
    }

    JSArray* array = uncheckedDowncast<JSArray>(callframe->argument(1));
    unsigned length = array->length();
    for (unsigned i = 0; i < length; i++) {
        arguments.append(array->getIndex(globalObject, i));
    }

    JSValue result;
    WTF::NakedPtr<JSC::Exception> exceptionPtr;
    JSValue thisValue = jsUndefined();

    if (callframe->argumentCount() > 3) {
        thisValue = callframe->argument(3);
    }

    JSValue restoreAsyncContext = {};
    InternalFieldTuple* asyncContextData = nullptr;
    auto setAsyncContext = callframe->argument(2);
    if (!setAsyncContext.isUndefined()) {
        asyncContextData = globalObject->m_asyncContextData.get();
        restoreAsyncContext = asyncContextData->getInternalField(0);
        asyncContextData->putInternalField(vm, 0, setAsyncContext);
    }

    JSC::profiledCall(globalObject, ProfilingReason::API, job, callData, thisValue, arguments, exceptionPtr);

    if (asyncContextData) {
        asyncContextData->putInternalField(vm, 0, restoreAsyncContext);
    }

    if (auto* exception = exceptionPtr.get()) {
        Bun__reportUnhandledError(globalObject, JSValue::encode(exception));
    }

    return JSValue::encode(jsUndefined());
}

extern "C" JSC::EncodedJSValue CryptoObject__create(JSGlobalObject*);
JSC_DEFINE_CUSTOM_GETTER(moduleNamespacePrototypeGetESModuleMarker, (JSGlobalObject * globalObject, JSC::EncodedJSValue encodedThisValue, PropertyName))
{
    JSValue thisValue = JSValue::decode(encodedThisValue);
    JSModuleNamespaceObject* moduleNamespaceObject = dynamicDowncast<JSModuleNamespaceObject>(thisValue);
    if (!moduleNamespaceObject || moduleNamespaceObject->m_hasESModuleMarker != WTF::TriState::True) {
        return JSC::JSValue::encode(jsUndefined());
    }

    return JSC::JSValue::encode(jsBoolean(true));
}

JSC_DEFINE_CUSTOM_SETTER(moduleNamespacePrototypeSetESModuleMarker, (JSGlobalObject * globalObject, JSC::EncodedJSValue encodedThisValue, JSC::EncodedJSValue encodedValue, PropertyName))
{
    auto& vm = JSC::getVM(globalObject);
    JSValue thisValue = JSValue::decode(encodedThisValue);
    JSModuleNamespaceObject* moduleNamespaceObject = dynamicDowncast<JSModuleNamespaceObject>(thisValue);
    if (!moduleNamespaceObject) {
        return false;
    }
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue value = JSValue::decode(encodedValue);
    WTF::TriState triState = value.toBoolean(globalObject) ? WTF::TriState::True : WTF::TriState::False;
    moduleNamespaceObject->m_hasESModuleMarker = triState;
    return true;
}

class NativeGlobals final : public JSC::JSNonFinalObject {
public:
    using Base = JSC::JSNonFinalObject;
    static constexpr unsigned StructureFlags = Base::StructureFlags | JSC::OverridesGetOwnPropertySlot | JSC::GetOwnPropertySlotIsImpureForPropertyAbsence;

    DECLARE_INFO;

    template<typename CellType, JSC::SubspaceAccess>
    static JSC::GCClient::IsoSubspace* subspaceFor(JSC::VM& vm)
    {
        STATIC_ASSERT_ISO_SUBSPACE_SHARABLE(NativeGlobals, Base);
        return &vm.plainObjectSpace();
    }

    static NativeGlobals* create(JSC::VM& vm, JSC::JSGlobalObject* globalObject)
    {
        auto* structure = JSC::Structure::create(vm, globalObject, jsNull(), JSC::TypeInfo(JSC::ObjectType, StructureFlags), info());
        auto* object = new (NotNull, JSC::allocateCell<NativeGlobals>(vm)) NativeGlobals(vm, structure);
        object->finishCreation(vm);
        object->convertToDictionary(vm);
        return object;
    }

    static bool getOwnPropertySlot(JSC::JSObject*, JSC::JSGlobalObject*, JSC::PropertyName, JSC::PropertySlot&);

private:
    NativeGlobals(JSC::VM& vm, JSC::Structure* structure)
        : Base(vm, structure)
    {
    }
};

void GlobalObject::finishCreation(VM& vm)
{
    Base::finishCreation(vm);
    if (Bun::codeGenerationFromStrings() != Bun::CodeGenerationFromStrings::Allowed)
        setEvalEnabled(false, Bun::codeGenerationFromStringsDisallowedMessage());
    ASSERT(inherits(info()));

    m_commonStrings.initialize();
    m_http2CommonStrings.initialize();
    m_bakeAdditions.initialize();
    m_markdownTagStrings.initialize();

    Bun::addNodeModuleConstructorProperties(vm, this);
    m_JSNodeHTTPServerSocketStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::createNodeHTTPServerSocketStructure(init.vm, init.owner));
        });

    m_JSDirentClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::initJSDirentClassStructure(init);
        });

    m_JSX509CertificateClassStructure.initLater([](LazyClassStructure::Initializer& init) {
        setupX509CertificateClassStructure(init);
    });

    m_JSWebViewClassStructure.initLater([](LazyClassStructure::Initializer& init) {
        Bun::setupJSWebViewClassStructure(init);
    });

    m_JSModuleGraphClassStructure.initLater([](LazyClassStructure::Initializer& init) {
        Bun::initJSModuleGraphClassStructure(init);
    });

    m_JSSignClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupJSSignClassStructure(init);
        });

    m_JSVerifyClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupJSVerifyClassStructure(init);
        });

    m_JSDiffieHellmanClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::setupDiffieHellmanClassStructure(init);
        });

    m_JSDiffieHellmanGroupClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::setupDiffieHellmanGroupClassStructure(init);
        });

    m_JSECDHClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::setupECDHClassStructure(init);
        });

    m_JSHmacClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupJSHmacClassStructure(init);
        });

    m_JSHashClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupJSHashClassStructure(init);
        });

    m_JSCipherClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupCipherClassStructure(init);
        });

    m_JSKeyObjectClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupKeyObjectClassStructure(init);
        });

    m_JSSecretKeyObjectClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupSecretKeyObjectClassStructure(init);
        });

    m_JSAsymmetricKeyObjectPrototype.initLater(
        [](const Initializer<JSObject>& init) {
            setupAsymmetricKeyObjectPrototype(init);
        });

    m_JSPublicKeyObjectClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupPublicKeyObjectClassStructure(init);
        });

    m_JSPrivateKeyObjectClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupPrivateKeyObjectClassStructure(init);
        });

    m_JSMIMEParamsClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            WebCore::setupJSMIMEParamsClassStructure(init);
        });

    m_JSMIMETypeClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            WebCore::setupJSMIMETypeClassStructure(init);
        });

    m_JSConnectionsListClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupConnectionsListClassStructure(init);
        });

    m_JSHTTPParserClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            setupHTTPParserClassStructure(init);
        });

    m_JSNodePerformanceHooksHistogramClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::setupJSNodePerformanceHooksHistogramClassStructure(init);
        });

    m_lazyStackCustomGetterSetter.initLater(
        [](const Initializer<CustomGetterSetter>& init) {
            init.set(CustomGetterSetter::create(init.vm, errorInstanceLazyStackCustomGetter, errorInstanceLazyStackCustomSetter));
        });

    m_JSDOMFileConstructor.initLater(
        [](const Initializer<JSObject>& init) {
            JSObject* fileConstructor = Bun::createJSDOMFileConstructor(init.vm, init.owner);
            init.set(fileConstructor);
        });

    m_cryptoObject.initLater(
        [](const Initializer<JSObject>& init) {
            JSC::JSGlobalObject* globalObject = init.owner;
            JSObject* crypto = JSValue::decode(CryptoObject__create(globalObject)).getObject();
            // Node defines `subtle` on Crypto.prototype with a brand check, not on
            // the instance; the getter above enforces the brand.
            JSObject* prototype = crypto->getPrototypeDirect().getObject();
            // A program compiled ahead of time counts `subtle` among what the prototype has, and may have made it immutable before this first read of `crypto`.
            JSC::AllowLazyMaterializationOfImmutableProperties allowMaterialization(init.vm);
            prototype->putDirectCustomAccessor(
                init.vm,
                Identifier::fromString(init.vm, "subtle"_s),
                JSC::CustomGetterSetter::create(init.vm, getterSubtleCrypto, setterSubtleCrypto),
                PropertyAttribute::DontDelete | PropertyAttribute::CustomAccessor);

            init.set(crypto);
        });

    m_lazyTestModuleObject.initLater(
        [](const Initializer<JSObject>& init) {
            JSC::JSGlobalObject* globalObject = init.owner;

            JSValue result = JSValue::decode(Bun__Jest__createTestModuleObject(globalObject));
            init.set(result.toObject(globalObject));
        });

    m_testMatcherUtilsObject.initLater(
        [](const Initializer<JSObject>& init) {
            JSValue result = JSValue::decode(ExpectMatcherUtils_createSigleton(init.owner));
            init.set(result.toObject(init.owner));
        });

    m_JSS3FileStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::createJSS3FileStructure(init.vm, init.owner));
        });

    m_S3ErrorStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::createS3ErrorStructure(init.vm, init.owner));
        });

    m_commonJSModuleObjectStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::createCommonJSModuleStructure(static_cast<Zig::GlobalObject*>(init.owner)));
        });

    m_JSSocketAddressDTOStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::JSSocketAddressDTO::createStructure(init.vm, init.owner));
        });

    m_JSReactElementStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::JSReactElement::createStructure(init.vm, init.owner));
        });

    m_JSMarkdownListItemMetaStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::MarkdownMeta::createListItemMetaStructure(init.vm, init.owner));
        });
    m_JSMarkdownListMetaStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::MarkdownMeta::createListMetaStructure(init.vm, init.owner));
        });
    m_JSMarkdownCellMetaStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::MarkdownMeta::createCellMetaStructure(init.vm, init.owner));
        });
    m_JSMarkdownLinkMetaStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::MarkdownMeta::createLinkMetaStructure(init.vm, init.owner));
        });

    m_JSSQLStatementStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(WebCore::createJSSQLStatementStructure(init.owner));
        });

    m_V8GlobalInternals.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, v8::shim::GlobalInternals>::Initializer& init) {
            init.set(
                v8::shim::GlobalInternals::create(
                    init.vm,
                    v8::shim::GlobalInternals::createStructure(init.vm, init.owner),
                    dynamicDowncast<Zig::GlobalObject>(init.owner)));
        });

    m_JSStatsClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::initJSStatsClassStructure(init);
        });

    m_JSStatsBigIntClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::initJSBigIntStatsClassStructure(init);
        });

    m_JSStatFSClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::initJSStatFSClassStructure(init);
        });

    m_JSStatFSBigIntClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            Bun::initJSBigIntStatFSClassStructure(init);
        });

    m_memoryFootprintStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(
                createMemoryFootprintStructure(
                    init.vm, static_cast<Zig::GlobalObject*>(init.owner)));
        });

    m_errorConstructorPrepareStackTraceInternalValue.initLater(
        [](const Initializer<JSFunction>& init) {
            init.set(JSFunction::create(init.vm, init.owner, 2, "ErrorPrepareStackTrace"_s, jsFunctionDefaultErrorPrepareStackTrace, ImplementationVisibility::Public));
        });

    // Change prototype from null to object for synthetic modules.
    m_moduleNamespaceObjectStructure.initLater(
        [](const Initializer<Structure>& init) {
            JSObject* moduleNamespacePrototype = JSC::constructEmptyObject(init.vm, init.owner->nullPrototypeObjectStructure());
            moduleNamespacePrototype->putDirectCustomAccessor(init.vm, init.vm.propertyNames->__esModule, CustomGetterSetter::create(init.vm, moduleNamespacePrototypeGetESModuleMarker, moduleNamespacePrototypeSetESModuleMarker), PropertyAttribute::DontEnum | PropertyAttribute::DontDelete | PropertyAttribute::CustomAccessor | 0);
            init.set(JSModuleNamespaceObject::createStructure(init.vm, init.owner, moduleNamespacePrototype));
        });

    m_vmModuleContextMap.initLater(
        [](const Initializer<JSWeakMap>& init) {
            init.set(JSWeakMap::create(init.vm, init.owner->weakMapStructure()));
        });

    m_JSBufferSubclassStructure.initLater(
        [](const Initializer<Structure>& init) {
            auto scope = DECLARE_TOP_EXCEPTION_SCOPE(init.vm);
            auto* globalObject = static_cast<Zig::GlobalObject*>(init.owner);
            auto* baseStructure = globalObject->typedArrayStructureWithTypedArrayType<JSC::TypeUint8>();
            JSC::Structure* subclassStructure = JSC::InternalFunction::createSubclassStructure(globalObject, globalObject->JSBufferConstructor(), baseStructure);
            scope.assertNoExceptionExceptTermination();
            init.set(subclassStructure);
        });
    m_JSResizableOrGrowableSharedBufferSubclassStructure.initLater(
        [](const Initializer<Structure>& init) {
            auto scope = DECLARE_TOP_EXCEPTION_SCOPE(init.vm);
            auto* globalObject = static_cast<Zig::GlobalObject*>(init.owner);
            auto* baseStructure = globalObject->resizableOrGrowableSharedTypedArrayStructureWithTypedArrayType<JSC::TypeUint8>();
            JSC::Structure* subclassStructure = JSC::InternalFunction::createSubclassStructure(globalObject, globalObject->JSBufferConstructor(), baseStructure);
            scope.assertNoExceptionExceptTermination();
            init.set(subclassStructure);
        });
    m_performMicrotaskVariadicFunction.initLater(
        [](const Initializer<JSFunction>& init) {
            init.set(JSFunction::create(init.vm, init.owner, 4, "performMicrotaskVariadic"_s, jsFunctionPerformMicrotaskVariadic, ImplementationVisibility::Public));
        });

    m_utilInspectOptionsStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::createUtilInspectOptionsStructure(init.vm, init.owner));
        });

    m_nodeErrorCache.initLater(
        [](const Initializer<JSObject>& init) {
            auto* structure = ErrorCodeCache::createStructure(
                init.vm,
                init.owner);

            init.set(ErrorCodeCache::create(init.vm, structure));
        });

    m_utilInspectStylizeNoColorFunction.initLater(
        [](const Initializer<JSFunction>& init) {
            init.set(JSC::JSFunction::create(init.vm, init.owner, utilInspectStylizeWithNoColorCodeGenerator(init.vm), init.owner));
        });

    m_wasmStreamingConsumeStreamFunction.initLater(
        [](const Initializer<JSFunction>& init) {
            init.set(JSC::JSFunction::create(init.vm, init.owner, wasmStreamingConsumeStreamCodeGenerator(init.vm), init.owner));
        });

    m_nativeMicrotaskTrampoline.initLater(
        [](const Initializer<JSFunction>& init) {
            init.set(JSFunction::create(init.vm, init.owner, 2, ""_s, functionNativeMicrotaskTrampoline, ImplementationVisibility::Public));
        });

    m_navigatorObject.initLater(
        [](const Initializer<JSObject>& init) {
            JSC::Identifier userAgentIdentifier = JSC::Identifier::fromString(init.vm, "userAgent"_s);
            JSC::Identifier platformIdentifier = JSC::Identifier::fromString(init.vm, "platform"_s);
            JSC::Identifier hardwareConcurrencyIdentifier = JSC::Identifier::fromString(init.vm, "hardwareConcurrency"_s);

            JSC::JSObject* obj = JSC::constructEmptyObject(init.owner, init.owner->objectPrototype(), 4);
            obj->putDirectAccessor(init.owner, userAgentIdentifier,
                JSC::GetterSetter::create(init.vm, init.owner, JSC::JSFunction::create(init.vm, init.owner, 0, "get userAgent"_s, navigatorUserAgentGetter, ImplementationVisibility::Public), nullptr),
                JSC::PropertyAttribute::Accessor | JSC::PropertyAttribute::ReadOnly);
            obj->putDirect(init.vm, init.vm.propertyNames->toStringTagSymbol,
                jsNontrivialString(init.vm, "Navigator"_s), PropertyAttribute::DontEnum | PropertyAttribute::ReadOnly);
            obj->putDirectAccessor(init.owner, platformIdentifier,
                JSC::GetterSetter::create(init.vm, init.owner, JSC::JSFunction::create(init.vm, init.owner, 0, "get platform"_s, navigatorPlatformGetter, ImplementationVisibility::Public), nullptr),
                JSC::PropertyAttribute::Accessor | JSC::PropertyAttribute::ReadOnly);
            obj->putDirectAccessor(init.owner, hardwareConcurrencyIdentifier,
                JSC::GetterSetter::create(init.vm, init.owner, JSC::JSFunction::create(init.vm, init.owner, 0, "get hardwareConcurrency"_s, navigatorHardwareConcurrencyGetter, ImplementationVisibility::Public), nullptr),
                JSC::PropertyAttribute::Accessor | JSC::PropertyAttribute::ReadOnly);
            init.set(obj);
        });

    this->m_jsonlParseResultStructure.initLater(
        [](const Initializer<Structure>& init) {
            // { values, read, done, error } — 4 properties at fixed offsets for fast allocation
            Structure* structure = init.owner->structureCache().emptyObjectStructureForPrototype(init.owner, init.owner->objectPrototype(), 4);
            PropertyOffset offset;
            structure = Structure::addPropertyTransition(init.vm, structure, Identifier::fromString(init.vm, "values"_s), 0, offset);
            RELEASE_ASSERT(offset == 0);
            structure = Structure::addPropertyTransition(init.vm, structure, Identifier::fromString(init.vm, "read"_s), 0, offset);
            RELEASE_ASSERT(offset == 1);
            structure = Structure::addPropertyTransition(init.vm, structure, Identifier::fromString(init.vm, "done"_s), 0, offset);
            RELEASE_ASSERT(offset == 2);
            structure = Structure::addPropertyTransition(init.vm, structure, Identifier::fromString(init.vm, "error"_s), 0, offset);
            RELEASE_ASSERT(offset == 3);
            init.set(structure);
        });

    this->m_pathParsedObjectStructure.initLater(
        [](const Initializer<Structure>& init) {
            // { root, dir, base, ext, name } — path.parse() result
            Structure* structure = init.owner->structureCache().emptyObjectStructureForPrototype(
                init.owner, init.owner->objectPrototype(), 5);
            PropertyOffset offset;
            structure = Structure::addPropertyTransition(init.vm, structure,
                Identifier::fromString(init.vm, "root"_s), 0, offset);
            RELEASE_ASSERT(offset == 0);
            structure = Structure::addPropertyTransition(init.vm, structure,
                Identifier::fromString(init.vm, "dir"_s), 0, offset);
            RELEASE_ASSERT(offset == 1);
            structure = Structure::addPropertyTransition(init.vm, structure,
                Identifier::fromString(init.vm, "base"_s), 0, offset);
            RELEASE_ASSERT(offset == 2);
            structure = Structure::addPropertyTransition(init.vm, structure,
                Identifier::fromString(init.vm, "ext"_s), 0, offset);
            RELEASE_ASSERT(offset == 3);
            structure = Structure::addPropertyTransition(init.vm, structure,
                init.vm.propertyNames->name, 0, offset);
            RELEASE_ASSERT(offset == 4);
            init.set(structure);
        });

    this->m_pendingVirtualModuleResultStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::PendingVirtualModuleResult::createStructure(init.vm, init.owner, init.owner->objectPrototype()));
        });

    this->m_JSSocketHandlersStructure.initLater(
        [](const Initializer<Structure>& init) {
            init.set(Bun::JSSocketHandlers::createStructure(init.vm, init.owner, JSC::jsNull()));
        });

    m_bunObject.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSObject>::Initializer& init) {
            init.set(Bun::createBunObject(init.vm, init.owner));
        });

    this->initGeneratedLazyClasses();

    m_NapiExternalStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(
                Bun::NapiExternal::createStructure(init.vm, init.owner, init.owner->objectPrototype()));
        });

    m_NapiPrototypeStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(
                Bun::NapiPrototype::createStructure(init.vm, init.owner, init.owner->objectPrototype()));
        });

    m_ServerRouteListStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(Bun::createServerRouteListStructure(init.vm, static_cast<Zig::GlobalObject*>(init.owner)));
        });

    m_JSBunRequestParamsPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSObject>::Initializer& init) {
            init.set(Bun::createJSBunRequestParamsPrototype(init.vm, static_cast<Zig::GlobalObject*>(init.owner)));
        });

    m_JSBunRequestStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(Bun::createJSBunRequestStructure(init.vm, static_cast<Zig::GlobalObject*>(init.owner)));
        });

    m_NapiHandleScopeImplStructure.initLater([](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
        init.set(Bun::NapiHandleScopeImpl::createStructure(init.vm, init.owner));
    });

    m_NapiTypeTagStructure.initLater([](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
        init.set(Bun::NapiTypeTag::createStructure(init.vm, init.owner));
    });

    m_NativePromiseContextStructure.initLater([](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
        init.set(Bun::NativePromiseContext::createStructure(init.vm, init.owner));
    });

    m_napiTypeTags.initLater([](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSWeakMap>::Initializer& init) {
        init.set(JSC::JSWeakMap::create(init.vm, init.owner->weakMapStructure()));
    });

    m_cachedGlobalProxyStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Structure>::Initializer& init) {
            init.set(
                JSC::JSGlobalProxy::createStructure(init.vm, init.owner, JSC::jsNull()));
        });

    m_subtleCryptoObject.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto& global = *static_cast<Zig::GlobalObject*>(init.owner);

            if (!global.m_subtleCrypto) {
                global.m_subtleCrypto = &WebCore::SubtleCrypto::create(global.scriptExecutionContext()).leakRef();
            }

            init.set(toJS<IDLInterface<SubtleCrypto>>(*init.owner, global, global.m_subtleCrypto).getObject());
        });

    m_NapiClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            init.setStructure(Zig::NapiClass::createStructure(init.vm, init.global, init.global->functionPrototype()));
        });

    m_JSArrayBufferControllerPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* prototype = createJSSinkControllerPrototype(init.vm, init.owner, WebCore::SinkID::ArrayBufferSink);
            init.set(prototype);
        });

    m_JSFileSinkControllerPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* prototype = createJSSinkControllerPrototype(init.vm, init.owner, WebCore::SinkID::FileSink);
            init.set(prototype);
        });

    m_JSReadableSinkControllerPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* prototype = createJSSinkControllerPrototype(init.vm, init.owner, WebCore::SinkID::HTTPResponseSink);
            init.set(prototype);
        });

    m_JSHTTPResponseController.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            auto* structure = createJSSinkControllerStructure(init.vm, init.owner, WebCore::SinkID::HTTPResponseSink);
            init.set(structure);
        });

    m_JSHTTPSResponseControllerPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* prototype = createJSSinkControllerPrototype(init.vm, init.owner, WebCore::SinkID::HTTPSResponseSink);
            init.set(prototype);
        });

    m_JSFetchTaskletChunkedRequestControllerPrototype.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* prototype = createJSSinkControllerPrototype(init.vm, init.owner, WebCore::SinkID::NetworkSink);
            init.set(prototype);
        });

    m_performanceObject.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* globalObject = static_cast<Zig::GlobalObject*>(init.owner);
            init.set(toJS(init.owner, globalObject, globalObject->performance().get()).getObject());
        });

    m_processEnvObject.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            auto* globalObject = static_cast<Zig::GlobalObject*>(init.owner);
            if (auto* sharedStore = globalObject->sharedEnvStore()) {
                init.set(Bun::createEnvironmentVariablesMap(globalObject, Ref { *sharedStore }).getObject());
            } else {
                init.set(Bun::createEnvironmentVariablesMap(globalObject).getObject());
            }
        });

    m_processObject.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Bun::Process>::Initializer& init) {
            auto* globalObject = defaultGlobalObject(init.owner);

            auto* process = Bun::Process::create(
                *globalObject, Bun::Process::createStructure(init.vm, init.owner, WebCore::JSEventEmitter::prototype(init.vm, *globalObject)));

            init.set(process);
        });

    m_lazyReadableStreamPrototypeMap.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSMap>::Initializer& init) {
            auto* map = JSC::JSMap::create(init.vm, init.owner->mapStructure());
            init.set(map);
        });

    m_requireMap.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSMap>::Initializer& init) {
            auto* map = JSC::JSMap::create(init.vm, init.owner->mapStructure());
            init.set(map);
        });

    m_requireFunctionUnbound.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                JSFunction::create(
                    init.vm,
                    init.owner,
                    commonJSRequireCodeGenerator(init.vm),
                    init.owner->globalScope(),
                    JSFunction::createStructure(init.vm, init.owner, RequireFunctionPrototype::create(init.owner))));
        });

    m_requireResolveFunctionUnbound.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                JSFunction::create(
                    init.vm,
                    init.owner,
                    commonJSRequireResolveCodeGenerator(init.vm),
                    init.owner->globalScope(),
                    JSFunction::createStructure(init.vm, init.owner, RequireResolveFunctionPrototype::create(init.owner))));
        });

    m_internalModuleRegistry.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, Bun::InternalModuleRegistry>::Initializer& init) {
            init.set(
                InternalModuleRegistry::create(
                    init.vm,
                    InternalModuleRegistry::createStructure(init.vm, init.owner)));
        });

    m_processBindingBuffer.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                ProcessBindingBuffer::create(
                    init.vm,
                    ProcessBindingBuffer::createStructure(init.vm, init.owner)));
        });

    m_processBindingConstants.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                ProcessBindingConstants::create(
                    init.vm,
                    ProcessBindingConstants::createStructure(init.vm, init.owner)));
        });

    m_processBindingFs.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                ProcessBindingFs::create(
                    init.vm,
                    ProcessBindingFs::createStructure(init.vm, init.owner)));
        });

    m_processBindingHTTPParser.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
            init.set(
                ProcessBindingHTTPParser::create(
                    init.vm,
                    ProcessBindingHTTPParser::createStructure(init.vm, init.owner)));
        });

    m_importMetaObjectStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            init.set(Zig::ImportMetaObject::createStructure(init.vm, init.owner));
        });

    m_importMetaBakeObjectStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            init.set(Zig::ImportMetaObject::createStructure(init.vm, init.owner, true));
        });

    m_asyncBoundFunctionStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            init.set(AsyncContextFrame::createStructure(init.vm, init.owner));
        });

    m_ipcParseHandleFunction.initLater([](const LazyProperty<JSC::JSGlobalObject, JSC::JSFunction>::Initializer& init) {
        init.set(JSC::JSFunction::create(init.vm, init.owner, WebCore::ipcParseHandleCodeGenerator(init.vm), init.owner));
    });

    m_ipcSerializeFunction.initLater([](const LazyProperty<JSC::JSGlobalObject, JSC::JSFunction>::Initializer& init) {
        init.set(JSC::JSFunction::create(init.vm, init.owner, WebCore::ipcSerializeCodeGenerator(init.vm), init.owner));
    });

    m_JSFileSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::FileSink);
            auto* structure = JSFileSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSFileSinkConstructor::create(init.vm, init.global, JSFileSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSArrayBufferSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::ArrayBufferSink);
            auto* structure = JSArrayBufferSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSArrayBufferSinkConstructor::create(init.vm, init.global, JSArrayBufferSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSHTTPResponseSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::HTTPResponseSink);
            auto* structure = JSHTTPResponseSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSHTTPResponseSinkConstructor::create(init.vm, init.global, JSHTTPResponseSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSNetworkSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::NetworkSink);
            auto* structure = JSNetworkSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSNetworkSinkConstructor::create(init.vm, init.global, JSNetworkSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSH3ResponseSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::H3ResponseSink);
            auto* structure = JSH3ResponseSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSH3ResponseSinkConstructor::create(init.vm, init.global, JSH3ResponseSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSH2ResponseSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::H2ResponseSink);
            auto* structure = JSH2ResponseSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSH2ResponseSinkConstructor::create(init.vm, init.global, JSH2ResponseSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSFetchRequestBodySinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::FetchRequestBodySink);
            auto* structure = JSFetchRequestBodySink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSFetchRequestBodySinkConstructor::create(init.vm, init.global, JSFetchRequestBodySinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSBufferClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = WebCore::createBufferPrototype(init.vm, init.global);
            auto* structure = WebCore::createBufferStructure(init.vm, init.global, JSValue(prototype));
            auto* constructor = WebCore::createBufferConstructor(init.vm, init.global, prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSCryptoKey.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(init.owner);
            auto* prototype = JSCryptoKey::createPrototype(init.vm, *globalObject);
            auto* structure = JSCryptoKey::createStructure(init.vm, init.owner, JSValue(prototype));
            init.set(structure);
        });

    m_JSHTTPSResponseSinkClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = createJSSinkPrototype(init.vm, init.global, WebCore::SinkID::HTTPSResponseSink);
            auto* structure = JSHTTPSResponseSink::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSHTTPSResponseSinkConstructor::create(init.vm, init.global, JSHTTPSResponseSinkConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSBufferListClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = JSBufferListPrototype::create(
                init.vm, init.global, JSBufferListPrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = JSBufferList::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSBufferListConstructor::create(
                init.vm, init.global, JSBufferListConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_callSiteStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = CallSitePrototype::create(init.vm, CallSitePrototype::createStructure(init.vm, init.global, init.global->objectPrototype()), init.global);
            auto* structure = CallSite::createStructure(init.vm, init.global, prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
        });

    m_JSStringDecoderClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = JSStringDecoderPrototype::create(
                init.vm, init.global, JSStringDecoderPrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = JSStringDecoder::createStructure(init.vm, init.global, prototype);
            auto* constructor = JSStringDecoderConstructor::create(
                init.vm, init.global, JSStringDecoderConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSDatabaseSyncClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = Bun::JSDatabaseSyncPrototype::create(
                init.vm, init.global, Bun::JSDatabaseSyncPrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = Bun::JSDatabaseSync::createStructure(init.vm, init.global, prototype);
            auto* constructor = Bun::JSDatabaseSyncConstructor::create(
                init.vm, init.global, Bun::JSDatabaseSyncConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSStatementSyncClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = Bun::JSStatementSyncPrototype::create(
                init.vm, init.global, Bun::JSStatementSyncPrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = Bun::JSStatementSync::createStructure(init.vm, init.global, prototype);
            auto* constructor = Bun::JSStatementSyncConstructor::create(
                init.vm, init.global, Bun::JSStatementSyncConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSStatementSyncIteratorClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            // Prototype chain: instance → iterator prototype → %IteratorPrototype%
            // so for-of / spread / Iterator helpers all work out of the box.
            auto* prototype = Bun::JSStatementSyncIteratorPrototype::create(
                init.vm, init.global, Bun::JSStatementSyncIteratorPrototype::createStructure(init.vm, init.global, init.global->iteratorPrototype()));
            auto* structure = Bun::JSStatementSyncIterator::createStructure(init.vm, init.global, prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
        });

    m_JSNodeSqliteSessionClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = Bun::JSNodeSqliteSessionPrototype::create(
                init.vm, init.global, Bun::JSNodeSqliteSessionPrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = Bun::JSNodeSqliteSession::createStructure(init.vm, init.global, prototype);
            auto* constructor = Bun::JSNodeSqliteSessionConstructor::create(
                init.vm, init.global, Bun::JSNodeSqliteSessionConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSNodeSqliteLimitsClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            // Node's DatabaseSyncLimits is a V8 ObjectTemplate: instances get a
            // per-template prototype whose own [[Prototype]] is Object.prototype.
            // Match the observable chain (limits → {} → Object.prototype).
            auto* prototype = JSC::constructEmptyObject(init.global, init.global->objectPrototype());
            auto* structure = Bun::JSNodeSqliteLimits::createStructure(init.vm, init.global, prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
        });

    m_JSNodeSqliteTagStoreClassStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            auto* prototype = Bun::JSNodeSqliteTagStorePrototype::create(
                init.vm, init.global, Bun::JSNodeSqliteTagStorePrototype::createStructure(init.vm, init.global, init.global->objectPrototype()));
            auto* structure = Bun::JSNodeSqliteTagStore::createStructure(init.vm, init.global, prototype);
            auto* constructor = Bun::JSNodeSqliteTagStoreConstructor::create(
                init.vm, init.global, Bun::JSNodeSqliteTagStoreConstructor::createStructure(init.vm, init.global, init.global->functionPrototype()), prototype);
            init.setPrototype(prototype);
            init.setStructure(structure);
            init.setConstructor(constructor);
        });

    m_JSFFIFunctionStructure.initLater(
        [](LazyClassStructure::Initializer& init) {
            init.setStructure(Zig::JSFFIFunction::createStructure(init.vm, init.global, init.global->functionPrototype()));
        });

    // Initialize LazyProperties for stdin/stderr/stdout
    m_bunStdin.initLater([](const LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
        init.set(JSC::JSValue::decode(BunObject__createBunStdin(init.owner)).getObject());
    });
    m_bunStderr.initLater([](const LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
        init.set(JSC::JSValue::decode(BunObject__createBunStderr(init.owner)).getObject());
    });
    m_bunStdout.initLater([](const LazyProperty<JSC::JSGlobalObject, JSC::JSObject>::Initializer& init) {
        init.set(JSC::JSValue::decode(BunObject__createBunStdout(init.owner)).getObject());
    });

    configureNodeVM(vm, this);

#if ENABLE(REMOTE_INSPECTOR)
    setInspectable(false);
#endif

    addBuiltinGlobals(vm);

#if ENABLE(AOT)
    if (JSC::AOT::Image::current()) {
        // hostDidCreateRealm() runs lazy property builders, which ask for the thread's default global object.
        if (!defaultGlobalObject())
            Bun__setDefaultGlobalObject(this);
        JSC::AOT::hostDidCreateRealm(this);
    }
#endif

    ASSERT(classInfo());
}

JSC_DEFINE_CUSTOM_GETTER(JSDOMFileConstructor_getter, (JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue, PropertyName))
{
    Zig::GlobalObject* bunGlobalObject = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    return JSValue::encode(
        bunGlobalObject->JSDOMFileConstructor());
}

JSC_DEFINE_CUSTOM_SETTER(JSDOMFileConstructor_setter,
    (JSC::JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue,
        JSC::EncodedJSValue value, JSC::PropertyName property))
{
    if (JSValue::decode(thisValue) != globalObject) {
        return false;
    }

    auto& vm = JSC::getVM(globalObject);
    globalObject->putDirect(vm, property, JSValue::decode(value), 0);
    return true;
}

// `console.Console` or `import { Console } from 'console';`
JSC_DEFINE_CUSTOM_GETTER(getConsoleConstructor, (JSGlobalObject * globalObject, EncodedJSValue thisValue, PropertyName property))
{
    auto& vm = JSC::getVM(globalObject);
    auto console = JSValue::decode(thisValue).getObject();
    JSC::JSFunction* createConsoleConstructor = JSC::JSFunction::create(vm, globalObject, consoleObjectCreateConsoleConstructorCodeGenerator(vm), globalObject);
    JSC::MarkedArgumentBuffer args;
    args.append(console);
    JSC::CallData callData = JSC::getCallData(createConsoleConstructor);
    NakedPtr<JSC::Exception> returnedException = nullptr;
    auto result = JSC::profiledCall(globalObject, ProfilingReason::API, createConsoleConstructor, callData, console, args, returnedException);
    if (returnedException) {
        auto scope = DECLARE_THROW_SCOPE(vm);
        throwException(globalObject, scope, returnedException.get());
        return {};
    }
    console->putDirect(vm, property, result, 0);
    return JSValue::encode(result);
}

// `console._stdout` is equal to `process.stdout`
JSC_DEFINE_CUSTOM_GETTER(getConsoleStdout, (JSGlobalObject * globalObject, EncodedJSValue thisValue, PropertyName property))
{
    auto& vm = JSC::getVM(globalObject);
    auto console = JSValue::decode(thisValue).getObject();
    auto global = uncheckedDowncast<Zig::GlobalObject>(globalObject);

    // instead of calling the constructor builtin, go through the process.stdout getter to ensure it's only created once.
    auto stdoutValue = global->processObject()->get(globalObject, Identifier::fromString(vm, "stdout"_s));
    if (!stdoutValue) return {};

    console->putDirect(vm, property, stdoutValue, PropertyAttribute::DontEnum | 0);
    return JSValue::encode(stdoutValue);
}

// `console._stderr` is equal to `process.stderr`
JSC_DEFINE_CUSTOM_GETTER(getConsoleStderr, (JSGlobalObject * globalObject, EncodedJSValue thisValue, PropertyName property))
{
    auto& vm = JSC::getVM(globalObject);
    auto console = JSValue::decode(thisValue).getObject();
    auto global = uncheckedDowncast<Zig::GlobalObject>(globalObject);

    // instead of calling the constructor builtin, go through the process.stdout getter to ensure it's only created once.
    auto stderrValue = global->processObject()->get(globalObject, Identifier::fromString(vm, "stderr"_s));
    if (!stderrValue) return {};

    console->putDirect(vm, property, stderrValue, PropertyAttribute::DontEnum | 0);
    return JSValue::encode(stderrValue);
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionToClass, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    // Mimick the behavior of class Foo {} for a regular JSFunction.
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto target = callFrame->argument(0).toObject(globalObject);
    auto name = callFrame->argument(1);
    JSObject* base = callFrame->argument(2).getObject();
    JSObject* prototypeBase = nullptr;
    RETURN_IF_EXCEPTION(scope, encodedJSValue());

    if (!base) {
        base = globalObject->functionPrototype();
    } else {
        auto proto = base->getIfPropertyExists(globalObject, vm.propertyNames->prototype);
        RETURN_IF_EXCEPTION(scope, encodedJSValue());
        if (proto) {
            if (auto protoObject = proto.getObject()) {
                prototypeBase = protoObject;
            }
        } else {
            JSC::throwTypeError(globalObject, scope, "Base class must have a prototype property"_s);
            return encodedJSValue();
        }
    }

    JSObject* prototype = prototypeBase ? JSC::constructEmptyObject(globalObject, prototypeBase) : JSC::constructEmptyObject(globalObject);
    RETURN_IF_EXCEPTION(scope, encodedJSValue());

    prototype->structure()->setMayBePrototype(true);
    prototype->putDirect(vm, vm.propertyNames->constructor, target, PropertyAttribute::DontEnum | 0);

    target->setPrototypeDirect(vm, base);
    target->putDirect(vm, vm.propertyNames->prototype, prototype, PropertyAttribute::DontEnum | 0);
    target->putDirect(vm, vm.propertyNames->name, name, PropertyAttribute::DontEnum | 0);

    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionCheckBufferRead, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    auto bufVal = callFrame->argument(0);
    auto offsetVal = callFrame->argument(1);
    auto byteLengthVal = callFrame->argument(2);

    ssize_t offset;
    Bun::V::validateInteger(scope, globalObject, offsetVal, "offset"_s, jsUndefined(), jsUndefined(), &offset);
    RETURN_IF_EXCEPTION(scope, {});

    if (bufVal.isCell() && bufVal.asCell()->inherits<JSC::JSScope>()) {
        bufVal = JSC::jsUndefined();
    }
    if (!bufVal.isCell()) return Bun::ERR::INVALID_ARG_TYPE(scope, globalObject, "buf"_s, "Buffer"_s, bufVal);
    auto* buf = dynamicDowncast<JSC::JSArrayBufferView>(bufVal.asCell());
    if (!buf) return Bun::ERR::INVALID_ARG_TYPE(scope, globalObject, "buf"_s, "Buffer"_s, bufVal);
    size_t byteLength = byteLengthVal.asNumber();
    ssize_t type = ((ssize_t)buf->length()) - byteLength;

    if (!(offset >= 0 && offset <= type)) {
        if (std::floor(offset) != offset) {
            Bun::V::validateNumber(scope, globalObject, offsetVal, jsUndefined(), jsUndefined(), jsUndefined());
            RETURN_IF_EXCEPTION(scope, {});
            return Bun::ERR::OUT_OF_RANGE(scope, globalObject, "offset"_s, "an integer"_s, offsetVal);
        }
        if (type < 0) return Bun::ERR::BUFFER_OUT_OF_BOUNDS(scope, globalObject, ""_s);
        return Bun::ERR::OUT_OF_RANGE(scope, globalObject, "offset"_s, makeString(">= 0 and <= "_s, type), offsetVal);
    }
    return JSValue::encode(jsUndefined());
}
extern "C" EncodedJSValue Bun__assignStreamIntoResumableSink(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue stream, JSC::EncodedJSValue sink)
{
    Zig::GlobalObject* globalThis = static_cast<Zig::GlobalObject*>(globalObject);
    return globalThis->assignStreamToResumableSink(JSValue::decode(stream), JSValue::decode(sink));
}
EncodedJSValue GlobalObject::assignStreamToResumableSink(JSValue stream, JSValue sink)
{
    auto& vm = this->vm();
    JSC::JSFunction* function = this->m_assignStreamToResumableSink.get();
    if (!function) {
        function = JSFunction::create(vm, this, readableStreamInternalsAssignStreamIntoResumableSinkCodeGenerator(vm).executable, this);
        this->m_assignStreamToResumableSink.set(vm, this, function);
    }

    auto callData = JSC::getCallData(function);
    JSC::MarkedArgumentBuffer arguments;
    arguments.append(stream);
    arguments.append(sink);

    WTF::NakedPtr<JSC::Exception> returnedException = nullptr;

    auto result = JSC::profiledCall(this, ProfilingReason::API, function, callData, JSC::jsUndefined(), arguments, returnedException);
    if (auto* exception = returnedException.get()) {
        return JSC::JSValue::encode(exception);
    }

    return JSC::JSValue::encode(result);
}

EncodedJSValue GlobalObject::assignToStream(JSValue stream, JSValue controller)
{
    auto& vm = this->vm();
    JSC::JSFunction* function = this->m_assignToStream.get();
    if (!function) {
        function = JSFunction::create(vm, this, readableStreamInternalsAssignToStreamCodeGenerator(vm).executable, this);
        this->m_assignToStream.set(vm, this, function);
    }

    auto callData = JSC::getCallData(function);
    JSC::MarkedArgumentBuffer arguments;
    arguments.append(stream);
    arguments.append(controller);

    WTF::NakedPtr<JSC::Exception> returnedException = nullptr;

    auto result = JSC::profiledCall(this, ProfilingReason::API, function, callData, JSC::jsUndefined(), arguments, returnedException);
    if (auto* exception = returnedException.get()) {
        return JSC::JSValue::encode(exception);
    }

    return JSC::JSValue::encode(result);
}

JSC::JSObject* GlobalObject::navigatorObject()
{
    return this->m_navigatorObject.get(this);
}

JSC_DEFINE_CUSTOM_GETTER(functionLazyNavigatorGetter,
    (JSC::JSGlobalObject * globalObject, JSC::EncodedJSValue thisValue,
        JSC::PropertyName))
{
    return JSC::JSValue::encode(static_cast<Zig::GlobalObject*>(globalObject)->navigatorObject());
}

JSC::GCClient::IsoSubspace* GlobalObject::subspaceForImpl(JSC::VM& vm)
{
    return WebCore::subspaceForImpl<GlobalObject, WebCore::UseCustomHeapCellType::Yes>(
        vm,
        [](auto& spaces) { return spaces.m_clientSubspaceForWorkerGlobalScope.get(); },
        [](auto& spaces, auto&& space) { spaces.m_clientSubspaceForWorkerGlobalScope = std::forward<decltype(space)>(space); },
        [](auto& spaces) { return spaces.m_subspaceForWorkerGlobalScope.get(); },
        [](auto& spaces, auto&& space) { spaces.m_subspaceForWorkerGlobalScope = std::forward<decltype(space)>(space); },
        [](auto& server) -> JSC::HeapCellType& { return server.m_heapCellTypeForJSWorkerGlobalScope; });
}

BUN_DECLARE_HOST_FUNCTION(WebCore__alert);
BUN_DECLARE_HOST_FUNCTION(WebCore__prompt);
BUN_DECLARE_HOST_FUNCTION(WebCore__confirm);

JSValue GlobalObject_getPerformanceObject(VM& vm, JSObject* globalObject)
{
    return uncheckedDowncast<Zig::GlobalObject>(globalObject)->performanceObject();
}

JSValue GlobalObject_getGlobalThis(VM& vm, JSObject* globalObject)
{
    return uncheckedDowncast<Zig::GlobalObject>(globalObject)->globalThis();
}

// This is like `putDirectBuiltinFunction` but for the global static list.
#define globalBuiltinFunction(vm, globalObject, identifier, function, attributes) JSC::JSGlobalObject::GlobalPropertyInfo(identifier, JSFunction::create(vm, function, globalObject), attributes)

void GlobalObject::addBuiltinGlobals(JSC::VM& vm)
{
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    m_builtinInternalFunctions->initialize(*this);

    auto clientData = WebCore::clientData(vm);
    auto& builtinNames = WebCore::builtinNames(vm);

    // ----- Private/Static Properties -----

    GlobalPropertyInfo staticGlobals[] = {
        GlobalPropertyInfo { builtinNames.startDirectStreamPrivateName(),
            JSC::JSFunction::create(vm, this, 1,
                String(), functionStartDirectStream, ImplementationVisibility::Public),
            PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | 0 },

        GlobalPropertyInfo { builtinNames.lazyPrivateName(),
            JSC::JSFunction::create(vm, this, 0, "@lazy"_s, JS2Native::jsDollarLazy, ImplementationVisibility::Public),
            PropertyAttribute::ReadOnly | PropertyAttribute::DontEnum | PropertyAttribute::DontDelete | 0 },

        GlobalPropertyInfo(builtinNames.makeGetterTypeErrorPrivateName(), JSFunction::create(vm, this, 2, String(), makeGetterTypeErrorForBuiltins, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.makeDOMExceptionPrivateName(), JSFunction::create(vm, this, 2, String(), makeDOMExceptionForBuiltins, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.peekPromiseStatusPrivateName(), JSFunction::create(vm, this, 1, String(), jsBunPeekPromiseStatus, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.peekPromiseSettledValuePrivateName(), JSFunction::create(vm, this, 1, String(), jsBunPeekPromiseSettledValue, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.pokePromiseAsHandledPrivateName(), JSFunction::create(vm, this, 1, String(), jsBunPokePromiseAsHandled, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.addAbortAlgorithmToSignalPrivateName(), JSFunction::create(vm, this, 2, String(), addAbortAlgorithmToSignal, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.removeAbortAlgorithmFromSignalPrivateName(), JSFunction::create(vm, this, 2, String(), removeAbortAlgorithmFromSignal, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.cloneArrayBufferPrivateName(), JSFunction::create(vm, this, 3, String(), cloneArrayBuffer, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.structuredCloneForStreamPrivateName(), JSFunction::create(vm, this, 1, String(), structuredCloneForStream, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.isAbortSignalPrivateName(), JSFunction::create(vm, this, 1, String(), isAbortSignal, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.getInternalWritableStreamPrivateName(), JSFunction::create(vm, this, 1, String(), getInternalWritableStream, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.createWritableStreamFromInternalPrivateName(), JSFunction::create(vm, this, 1, String(), createWritableStreamFromInternal, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.fulfillModuleSyncPrivateName(), JSFunction::create(vm, this, 1, String(), functionFulfillModuleSync, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.esmNamespaceForCjsPrivateName(), JSFunction::create(vm, this, 1, String(), functionEsmNamespaceForCjs, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.esmRegistryHasEvaluatedPrivateName(), JSFunction::create(vm, this, 1, String(), functionEsmRegistryHasEvaluated, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.esmRegistryDeletePrivateName(), JSFunction::create(vm, this, 1, String(), functionEsmRegistryDelete, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.esmRegistryEvaluatedKeysPrivateName(), JSFunction::create(vm, this, 0, String(), functionEsmRegistryEvaluatedKeys, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.esmLoadSyncPrivateName(), JSFunction::create(vm, this, 1, String(), functionEsmLoadSync, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(vm.propertyNames->builtinNames().ArrayBufferPrivateName(), arrayBufferConstructor(), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.internalModuleRegistryPrivateName(), this->internalModuleRegistry(), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.processBindingConstantsPrivateName(), this->processBindingConstants(), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.requireMapPrivateName(), this->requireMap(), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | 0),
        GlobalPropertyInfo(builtinNames.TextDecoderDecodePrivateName(), JSFunction::create(vm, this, 1, String(), WebCore::TextDecoderPrototype__decodeCallback, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.TextEncoderStreamEncoderPrivateName(), JSTextEncoderStreamEncoderConstructor(), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | 0),
        GlobalPropertyInfo(builtinNames.makeErrorWithCodePrivateName(), JSFunction::create(vm, this, 2, String(), jsFunctionMakeErrorWithCode, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.toClassPrivateName(), JSFunction::create(vm, this, 1, String(), jsFunctionToClass, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.inheritsPrivateName(), JSFunction::create(vm, this, 1, String(), jsFunctionInherits, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.makeAbortErrorPrivateName(), JSFunction::create(vm, this, 1, String(), jsFunctionMakeAbortError, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.checkBufferReadPrivateName(), JSFunction::create(vm, this, 1, String(), jsFunctionCheckBufferRead, ImplementationVisibility::Public), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
        GlobalPropertyInfo(builtinNames.nativesPrivateName(), NativeGlobals::create(vm, this), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly),
    };
    addStaticGlobals(staticGlobals);

    // TODO: most/all of these private properties can be made as static globals.
    // i've noticed doing it as is will work somewhat but getDirect() wont be able to find them

    putDirectBuiltinFunction(vm, this, builtinNames.createFIFOPrivateName(), streamInternalsCreateFIFOCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.createEmptyReadableStreamPrivateName(), readableStreamCreateEmptyReadableStreamCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.readableStreamTextStreamPrivateName(), readableStreamInternalsReadableStreamTextStreamCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.createUsedReadableStreamPrivateName(), readableStreamCreateUsedReadableStreamCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.createNativeReadableStreamPrivateName(), readableStreamCreateNativeReadableStreamCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.requireESMPrivateName(), commonJSRequireESMCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.loadEsmIntoCjsPrivateName(), commonJSLoadEsmIntoCjsCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectBuiltinFunction(vm, this, builtinNames.internalRequirePrivateName(), commonJSInternalRequireCodeGenerator(vm), PropertyAttribute::Builtin | PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);

    putDirectBuiltinFunction(vm, this, builtinNames.overridableRequirePrivateName(), commonJSOverridableRequireCodeGenerator(vm), 0);

    putDirectNativeFunction(vm, this, builtinNames.createUninitializedArrayBufferPrivateName(), 1, functionCreateUninitializedArrayBuffer, ImplementationVisibility::Public, NoIntrinsic, PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectNativeFunction(vm, this, builtinNames.resolveSyncPrivateName(), 1, functionImportMeta__resolveSyncPrivate, ImplementationVisibility::Public, NoIntrinsic, PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    putDirectNativeFunction(vm, this, builtinNames.createInternalModuleByIdPrivateName(), 1, InternalModuleRegistry::jsCreateInternalModuleById, ImplementationVisibility::Public, NoIntrinsic, PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);

    putDirectNativeFunction(vm, this,
        builtinNames.createCommonJSModulePrivateName(),
        2,
        Bun::jsFunctionCreateCommonJSModule,
        ImplementationVisibility::Public,
        NoIntrinsic,
        PropertyAttribute::ReadOnly | PropertyAttribute::DontDelete | 0);
    putDirectNativeFunction(vm, this,
        builtinNames.evaluateCommonJSModulePrivateName(),
        2,
        Bun::jsFunctionEvaluateCommonJSModule,
        ImplementationVisibility::Public,
        NoIntrinsic,
        PropertyAttribute::ReadOnly | PropertyAttribute::DontDelete | 0);
    putDirectNativeFunction(vm, this,
        builtinNames.evictIsolationSourceProviderCachePrivateName(),
        1,
        jsFunctionEvictIsolationSourceProviderCache,
        ImplementationVisibility::Public,
        NoIntrinsic,
        PropertyAttribute::ReadOnly | PropertyAttribute::DontDelete | 0);

    putDirectCustomAccessor(vm, static_cast<JSVMClientData*>(vm.clientData)->builtinNames().BufferPrivateName(), JSC::CustomGetterSetter::create(vm, JSBuffer_getter, nullptr), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.lazyStreamPrototypeMapPrivateName(), JSC::CustomGetterSetter::create(vm, functionLazyLoadStreamPrototypeMap_getter, nullptr), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.TransformStreamPrivateName(), CustomGetterSetter::create(vm, TransformStream_getter, nullptr), attributesForStructure(static_cast<unsigned>(PropertyAttribute::DontEnum)) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.TransformStreamDefaultControllerPrivateName(), CustomGetterSetter::create(vm, TransformStreamDefaultController_getter, nullptr), attributesForStructure(static_cast<unsigned>(PropertyAttribute::DontEnum)) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableByteStreamControllerPrivateName(), CustomGetterSetter::create(vm, ReadableByteStreamController_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableStreamPrivateName(), CustomGetterSetter::create(vm, ReadableStream_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableStreamBYOBReaderPrivateName(), CustomGetterSetter::create(vm, ReadableStreamBYOBReader_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableStreamBYOBRequestPrivateName(), CustomGetterSetter::create(vm, ReadableStreamBYOBRequest_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableStreamDefaultControllerPrivateName(), CustomGetterSetter::create(vm, ReadableStreamDefaultController_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.ReadableStreamDefaultReaderPrivateName(), CustomGetterSetter::create(vm, ReadableStreamDefaultReader_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.WritableStreamPrivateName(), CustomGetterSetter::create(vm, WritableStream_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.WritableStreamDefaultControllerPrivateName(), CustomGetterSetter::create(vm, WritableStreamDefaultController_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.WritableStreamDefaultWriterPrivateName(), CustomGetterSetter::create(vm, WritableStreamDefaultWriter_getter, nullptr), attributesForStructure(PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly) | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.AbortControllerPrivateName(), CustomGetterSetter::create(vm, AbortController_getter, nullptr), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | PropertyAttribute::CustomValue);
    putDirectCustomAccessor(vm, builtinNames.AbortSignalPrivateName(), CustomGetterSetter::create(vm, AbortSignal_getter, nullptr), PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly | PropertyAttribute::CustomValue);

    // ----- Public Properties -----

    // a direct accessor (uses js functions for get and set) cannot be on the lookup table. i think.
    putDirectAccessor(
        this,
        builtinNames.selfPublicName(),
        JSC::GetterSetter::create(
            vm,
            this,
            JSFunction::create(vm, this, 0, "get"_s, functionGetSelf, ImplementationVisibility::Public),
            JSFunction::create(vm, this, 0, "set"_s, functionSetSelf, ImplementationVisibility::Public)),
        PropertyAttribute::Accessor | 0);

    // TODO: this should be usable on the lookup table. it crashed las time i tried it
    putDirectCustomAccessor(vm, JSC::Identifier::fromString(vm, "onmessage"_s), JSC::CustomGetterSetter::create(vm, globalOnMessage, setGlobalOnMessage), 0);
    putDirectCustomAccessor(vm, JSC::Identifier::fromString(vm, "onerror"_s), JSC::CustomGetterSetter::create(vm, globalOnError, setGlobalOnError), 0);

    // ----- Extensions to Built-in objects -----

    JSC::JSObject* errorConstructor = this->errorConstructor();
    errorConstructor->putDirectNativeFunction(vm, this, JSC::Identifier::fromString(vm, "captureStackTrace"_s), 2, errorConstructorFuncCaptureStackTrace, ImplementationVisibility::Public, JSC::NoIntrinsic, PropertyAttribute::DontEnum | 0);
    errorConstructor->putDirectNativeFunction(vm, this, JSC::Identifier::fromString(vm, "appendStackTrace"_s), 2, errorConstructorFuncAppendStackTrace, ImplementationVisibility::Private, JSC::NoIntrinsic, PropertyAttribute::DontEnum | 0);
    errorConstructor->putDirectCustomAccessor(vm, JSC::Identifier::fromString(vm, "prepareStackTrace"_s), JSC::CustomGetterSetter::create(vm, errorConstructorPrepareStackTraceGetter, errorConstructorPrepareStackTraceSetter), PropertyAttribute::DontEnum | PropertyAttribute::CustomValue);
    {
        JSC::PutPropertySlot stackTraceLimitSlot(errorConstructor);
        errorConstructor->methodTable()->put(errorConstructor, this, JSC::Identifier::fromString(vm, "stackTraceLimit"_s), jsNumber(DEFAULT_ERROR_STACK_TRACE_LIMIT), stackTraceLimitSlot);
        scope.assertNoExceptionExceptTermination();
        RETURN_IF_EXCEPTION(scope, );
    }

    JSC::JSObject* consoleObject = this->get(this, JSC::Identifier::fromString(vm, "console"_s)).getObject();
    scope.assertNoExceptionExceptTermination();
    RETURN_IF_EXCEPTION(scope, );
    consoleObject->putDirectBuiltinFunction(vm, this, vm.propertyNames->asyncIteratorSymbol, consoleObjectAsyncIteratorCodeGenerator(vm), PropertyAttribute::Builtin | 0);
    consoleObject->putDirectBuiltinFunction(vm, this, clientData->builtinNames().writePublicName(), consoleObjectWriteCodeGenerator(vm), PropertyAttribute::Builtin | 0);
    consoleObject->putDirectCustomAccessor(vm, Identifier::fromString(vm, "Console"_s), CustomGetterSetter::create(vm, getConsoleConstructor, nullptr), PropertyAttribute::CustomValue | 0);
    consoleObject->putDirectCustomAccessor(vm, Identifier::fromString(vm, "_stdout"_s), CustomGetterSetter::create(vm, getConsoleStdout, nullptr), PropertyAttribute::DontEnum | PropertyAttribute::CustomValue | 0);
    consoleObject->putDirectCustomAccessor(vm, Identifier::fromString(vm, "_stderr"_s), CustomGetterSetter::create(vm, getConsoleStderr, nullptr), PropertyAttribute::DontEnum | PropertyAttribute::CustomValue | 0);
    // A test's console in Jest and Vitest has none. Where there is one, React's development build reads into the props of what it renders.
    if (isBunTest) {
        consoleObject->deleteProperty(this, Identifier::fromString(vm, "timeStamp"_s));
        RETURN_IF_EXCEPTION(scope, );
    }
}

// ===================== start conditional builtin globals =====================
// These functions register globals based on runtime conditions (e.g. CLI flags,
// environment variables, etc.). See `Run.addConditionalGlobals()` in bun_js.zig
// for where these are called.

/// `globalThis.gc()` is an alias for `Bun.gc(true)`
/// Note that `vm` is a `VirtualMachine*`
extern "C" size_t Bun__gc(void* vm, bool sync);
JSC_DEFINE_HOST_FUNCTION(functionJsGc,
    (JSC::JSGlobalObject * global, JSC::CallFrame* callFrame))
{
    Zig::GlobalObject* globalObject = defaultGlobalObject(global);
    Bun__gc(globalObject->bunVM(), true);
    return JSValue::encode(jsUndefined());
}

extern "C" [[ZIG_EXPORT(nothrow)]] void JSC__JSGlobalObject__addGc(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    if (auto* zigGlobal = defaultGlobalObject(globalObject))
        zigGlobal->m_exposeGC = true;
    globalObject->putDirectNativeFunction(vm, globalObject, JSC::Identifier::fromString(vm, "gc"_s), 0, functionJsGc, ImplementationVisibility::Public, JSC::NoIntrinsic, PropertyAttribute::DontEnum | 0);
}

extern "C" [[ZIG_EXPORT(nothrow)]] double JSC__JSGlobalObject__jsDateNow(JSC::JSGlobalObject* globalObject)
{
    return globalObject->jsDateNow();
}

// ====================== end conditional builtin globals ======================

uint8_t GlobalObject::drainMicrotasks()
{
    auto& vm = this->vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    if (auto* exception = scope.exception()) [[unlikely]] {
        if (vm.isTerminationException(exception)) [[unlikely]] {
            return 1;
        }

#if ASSERT_ENABLED
        (void)scope.tryClearException();
        // We should not have an exception here.
        // But it's an easy mistake to make.
        // Let's log it so that we can debug this.
        Bun__reportError(this, JSValue::encode(exception));

        // And re-throw it to preserve the production behavior.
        auto throwScope = DECLARE_THROW_SCOPE(vm);
        throwScope.throwException(this, exception);
        throwScope.release();
#endif
    }
    scope.assertNoExceptionExceptTermination();
    if (vm.executionForbidden()) return 1;

    if (auto nextTickQueue = this->m_nextTickQueue.get()) {
        nextTickQueue->drain(vm, this);
        if (auto* exception = scope.exception()) {
            if (vm.isTerminationException(exception)) {
                return 1;
            }
            (void)scope.tryClearException();
            this->reportUncaughtExceptionAtEventLoop(this, exception);
            return 0;
        }
    }
    vm.drainMicrotasks();
    if (auto* exception = scope.exception()) {
        if (vm.isTerminationException(exception)) {
            return 1;
        }
        (void)scope.tryClearException();
        this->reportUncaughtExceptionAtEventLoop(this, exception);
    }

    return 0;
}

extern "C" uint8_t JSC__JSGlobalObject__drainMicrotasks(Zig::GlobalObject* globalObject)
{
    return globalObject->drainMicrotasks();
}

extern "C" EncodedJSValue JSC__JSGlobalObject__getHTTP2CommonString(Zig::GlobalObject* globalObject, uint32_t hpack_index)
{
    auto value = globalObject->http2CommonStrings().getStringFromHPackIndex(hpack_index, globalObject);
    if (value != nullptr) {
        return JSValue::encode(value);
    }
    return JSValue::encode(JSValue::JSUndefined);
}

template<class Visitor, class T> static void visitGlobalObjectMember(Visitor& visitor, T& anything)
{
    anything.visit(visitor);
}

template<class Visitor, class T> static void visitGlobalObjectMember(Visitor& visitor, WriteBarrier<T>& barrier)
{
    visitor.append(barrier);
}

template<class Visitor, class T> static void visitGlobalObjectMember(Visitor& visitor, std::unique_ptr<T>& ptr)
{
    // The two unique_ptr members (m_builtinInternalFunctions, m_constructors) are
    // populated in the constructor initializer list, so in steady state this is
    // never null. The guard exists because the concurrent marker can visit a
    // Zig::GlobalObject picked up via conservative stack scan while its own
    // IsoSubspace slot is being recycled from a previously-destroyed global whose
    // unique_ptr members were reset to null by ~unique_ptr(); until placement-new
    // re-initializes them there is a brief window where the pointer reads as null.
    if (ptr) [[likely]]
        ptr->visit(visitor);
}

template<class Visitor, class T, size_t n> static void visitGlobalObjectMember(Visitor& visitor, std::array<WriteBarrier<T>, n>& barriers)
{
    visitor.append(barriers.begin(), barriers.end());
}

template<typename Visitor>
void GlobalObject::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    GlobalObject* thisObject = uncheckedDowncast<GlobalObject>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitChildren(thisObject, visitor);

    {
        // The GC thread has to grab the GC lock even though it is not mutating the containers.
        Locker locker { thisObject->m_gcLock };

        for (auto& structure : thisObject->m_structures.values())
            visitor.append(structure);

        for (auto& guarded : thisObject->m_guardedObjects)
            guarded->visitAggregate(visitor);
    }

#define VISIT_GLOBALOBJECT_GC_MEMBER(visibility, T, name) \
    visitGlobalObjectMember(visitor, thisObject->name);
    FOR_EACH_GLOBALOBJECT_GC_MEMBER(VISIT_GLOBALOBJECT_GC_MEMBER)
#undef VISIT_GLOBALOBJECT_GC_MEMBER

    WebCore::clientData(thisObject->vm())->httpHeaderIdentifiers().visit<Visitor>(visitor);

    thisObject->visitGeneratedLazyClasses<Visitor>(thisObject, visitor);
    thisObject->visitAdditionalChildrenInGCThread<Visitor>(visitor);
}

extern "C" bool JSGlobalObject__setTimeZone(JSC::JSGlobalObject* globalObject, const ZigString* timeZone)
{
    auto& vm = JSC::getVM(globalObject);

    if (WTF::setTimeZoneOverride(Zig::toString(*timeZone))) {
        Bun::resetDateCachesAfterTimeZoneChange(vm);
        return true;
    }

    return false;
}

extern "C" void JSGlobalObject__requestTermination(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    vm.ensureTerminationException();
    vm.setHasTerminationRequest();
}

extern "C" void JSGlobalObject__clearTerminationException(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    // Clear the request for the termination exception to be thrown
    vm.clearHasTerminationRequest();
    // In case it actually has been thrown, clear the exception itself as well.
    // tryClearException() refuses to clear termination exceptions, so use
    // TopExceptionScope::clearException() which clears unconditionally —
    // this function's whole purpose is to clear that specific exception so
    // execution can resume (e.g. for process.on('exit') after terminate()).
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    if (scope.exception() && vm.isTerminationException(scope.exception())) {
        scope.clearException();
    }
}

extern "C" void Bun__queueTask(JSC::JSGlobalObject*, WebCore::EventLoopTask* task);
extern "C" void Bun__queueTaskAfterYield(JSC::JSGlobalObject*, WebCore::EventLoopTask* task);
extern "C" void Bun__queueTaskConcurrently(JSC::JSGlobalObject*, WebCore::EventLoopTask* task);
extern "C" [[ZIG_EXPORT(check_slow)]] void Bun__performTask(Zig::GlobalObject* globalObject, WebCore::EventLoopTask* task)
{
    task->performTask(*globalObject->scriptExecutionContext());
}

extern "C" void Bun__deleteEventLoopTask(WebCore::EventLoopTask* task)
{
    // Free without running. Destroys the captured WTF::Function (and any
    // Ref<> it holds) so queued cross-thread tasks don't pin their owner
    // past VM teardown.
    delete task;
}

RefPtr<Performance> GlobalObject::performance()
{
    if (!m_performance) {
        auto* context = this->scriptExecutionContext();
        double nanoTimeOrigin = Bun__readOriginTimerStart(this->bunVM());
        auto timeOrigin = MonotonicTime::fromRawSeconds(nanoTimeOrigin / 1000.0);
        m_performance = Performance::create(context, timeOrigin);
    }

    return m_performance;
}

void GlobalObject::queueTask(WebCore::EventLoopTask* task)
{
    Bun__queueTask(this, task);
}

void GlobalObject::queueTaskAfterYield(WebCore::EventLoopTask* task)
{
    Bun__queueTaskAfterYield(this, task);
}

void GlobalObject::queueTaskConcurrently(WebCore::EventLoopTask* task)
{
    Bun__queueTaskConcurrently(this, task);
}

extern "C" void Bun__handleRejectedPromise(Zig::GlobalObject* JSGlobalObject, JSC::JSPromise* promise);

void GlobalObject::handleRejectedPromises()
{
    if (m_aboutToBeNotifiedRejectedPromises.isEmpty()) [[likely]]
        return;

    JSC::VM& virtual_machine = vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(virtual_machine);
    do {
        // Move the whole list out under one cellLock, then iterate linearly —
        // the same pattern JSC's VM::didExhaustMicrotaskQueue and WebCore's
        // RejectedPromiseTracker use.
        JSC::MarkedArgumentBuffer promises;
        m_aboutToBeNotifiedRejectedPromises.drainTo(this, promises);
        RELEASE_ASSERT(!promises.hasOverflowed());
        // Expose the not-yet-processed tail so promiseRejectionTracker(Handle)
        // can tell "still pending" apart from "already notified". Linked as a
        // stack so a re-entrant handleRejectedPromises() (a handler that ticks
        // the event loop) restores the outer frame instead of nulling it.
        InFlightRejections inflight { &promises, 0, m_rejectedPromisesBeingProcessed };
        WTF::SetForScope inflightScope(m_rejectedPromisesBeingProcessed, &inflight);
        for (size_t i = 0, size = promises.size(); i < size; ++i) {
            auto* promise = static_cast<JSC::JSPromise*>(promises.at(i).asCell());
            if (promise->isHandled())
                continue;
            inflight.index = i + 1;
            if (inflight.pendingSet)
                inflight.pendingSet->remove(promise);

            Bun__handleRejectedPromise(this, promise);
            if (auto ex = scope.exception()) {
                if (virtual_machine.isTerminationException(ex)) [[unlikely]]
                    return;
                (void)scope.tryClearException();
                this->reportUncaughtExceptionAtEventLoop(this, ex);
            }
        }
        // An unhandledRejection handler may itself reject a promise; loop
        // until the list stays empty.
    } while (!m_aboutToBeNotifiedRejectedPromises.isEmpty());
}

DEFINE_VISIT_CHILDREN(GlobalObject);

template<typename Visitor>
void GlobalObject::visitAdditionalChildrenInGCThread(Visitor& visitor)
{
    GlobalObject* thisObject = this;
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());

    thisObject->globalEventScope->visitJSEventListeners(visitor);

    thisObject->m_aboutToBeNotifiedRejectedPromises.visit(thisObject, visitor);

    ScriptExecutionContext* context = thisObject->scriptExecutionContext();
    visitor.addOpaqueRoot(context);
}

DEFINE_VISIT_ADDITIONAL_CHILDREN_IN_GC_THREAD(GlobalObject);

template<typename Visitor>
void GlobalObject::visitOutputConstraints(JSCell* cell, Visitor& visitor)
{
    auto* thisObject = uncheckedDowncast<GlobalObject>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitOutputConstraints(thisObject, visitor);
    thisObject->visitAdditionalChildrenInGCThread(visitor);
}

template void GlobalObject::visitOutputConstraints(JSCell*, AbstractSlotVisitor&);
template void GlobalObject::visitOutputConstraints(JSCell*, SlotVisitor&);

// void GlobalObject::destroy(JSCell* cell)
// {
//     uncheckedDowncast<Zig::GlobalObject>(cell)->Zig::GlobalObject::~Zig::GlobalObject();
// }

// template<typename Visitor>
// void GlobalObject::visitChildrenImpl(JSCell* cell, Visitor& visitor)
// {
//     Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(cell);
//     ASSERT_GC_OBJECT_INHERITS(thisObject, info());
//     Base::visitChildren(thisObject, visitor);

//     {
//         // The GC thread has to grab the GC lock even though it is not mutating the containers.
//         Locker locker { thisObject->m_gcLock };

//         for (auto& structure : thisObject->m_structures.values())
//             visitor.append(structure);

//         for (auto& guarded : thisObject->m_guardedObjects)
//             guarded->visitAggregate(visitor);
//     }

//     for (auto& constructor : thisObject->constructors().array())
//         visitor.append(constructor);

//     thisObject->m_builtinInternalFunctions.visit(visitor);
// }

// DEFINE_VISIT_CHILDREN(Zig::GlobalObject);

void GlobalObject::clearModuleRegistry()
{
    // JSModuleLoader::clearAll() acquires moduleLoader->cellLock() internally.
    this->moduleLoader()->clearAll();
    this->requireMap()->clear(this);
}

void GlobalObject::reload()
{
    auto& vm = this->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    this->clearModuleRegistry();
    RETURN_IF_EXCEPTION(scope, );

    // If we run the GC every time, we will never get the SourceProvider cache hit.
    // So we run the GC every other time.
    if ((this->reloadCount++ + 1) % 2 == 0) {
        this->vm().heap.collectSync();
    }
}

extern "C" [[ZIG_EXPORT(check_slow)]] void JSC__JSGlobalObject__reload(JSC::JSGlobalObject* arg0)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(arg0);
    globalObject->reload();
}

extern "C" void JSC__JSGlobalObject__queueMicrotaskCallback(Zig::GlobalObject* globalObject, void* ptr, MicrotaskCallback callback)
{
    JSFunction* function = globalObject->nativeMicrotaskTrampoline();

#if ASSERT_ENABLED
    ASSERT_WITH_MESSAGE(function, "Invalid microtask function");
    ASSERT_WITH_MESSAGE(ptr, "Invalid microtask context");
    ASSERT_WITH_MESSAGE(callback, "Invalid microtask callback");
#endif

    // Do not use JSCell* here because the GC will try to visit it.
    // Use BunInvokeJobWithArguments to pass the two arguments (ptr and callback) to the trampoline function
    JSC::QueuedTask task { nullptr, JSC::InternalMicrotask::BunInvokeJobWithArguments, 0, globalObject, function, JSValue(std::bit_cast<double>(reinterpret_cast<uintptr_t>(ptr))), JSValue(std::bit_cast<double>(reinterpret_cast<uintptr_t>(callback))) };
    globalObject->vm().queueMicrotask(WTF::move(task));
}

// The files that `bun test --aot` and `bun run --aot` compile are on disk, where each can change.
static bool isInExecutable(const WTF::String& path)
{
#if ENABLE(AOT)
    return Bun::isFileInExecutable(path) || (!Bun::runsCompiledModules() && Bun::isCompiledModule(path));
#else
    UNUSED_PARAM(path);
    return false;
#endif
}

JSC::Identifier GlobalObject::moduleLoaderResolve(JSGlobalObject* jsGlobalObject,
    JSModuleLoader* loader, JSValue key,
    JSValue referrer, RefPtr<JSC::ScriptFetcher>, bool)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(jsGlobalObject);

    ErrorableString res;
    res.success = false;

    BunString keyZ;
    String keyHolder;
    String queryOfFileURL;
    if (key.isString()) {
        WTF::String moduleName = uncheckedDowncast<JSString>(key)->value(globalObject);
        if (moduleName.startsWith("file://"_s)) {
            auto url = WTF::URL(moduleName);
            if (url.isValid() && !url.isEmpty()) {
                keyHolder = url.fileSystemPath();
                if (!keyHolder.isNull() && !url.query().isEmpty())
                    queryOfFileURL = url.queryWithLeadingQuestionMark().toString();
                else if (keyHolder.isNull())
                    keyHolder = Bun::pathAndQueryOfFileURL(url);
                keyZ = Bun::toStringRef(keyHolder);
            } else {
                keyZ = Bun::toStringRef(moduleName);
            }
        } else {
            keyZ = Bun::toStringRef(moduleName);
        }

    } else {
        keyZ = Bun::toStringRef(globalObject, key);
    }
    BunString referrerZ = referrer && !referrer.isUndefinedOrNull() && referrer.isString() ? Bun::toStringRef(globalObject, referrer) : BunStringEmpty;
    auto& vm = globalObject->vm();
    WTF::String keyString = keyZ.toWTFString();
    WTF::String referrerString = referrerZ.toWTFString();
    bool moduleMocksRun = !globalObject->onLoadPlugins.runningModuleMocks.isEmpty();
    if (!keyString.isEmpty() && !keyString[0] && Bun::moduleMockImportsByKey(globalObject, referrerString)) [[unlikely]] {
        keyZ.deref();
        referrerZ.deref();
        return Identifier::fromString(vm, moduleMocksRun ? Bun::keyOfImportWhileModuleMocksRun(globalObject, keyString.substring(1), referrerString, true) : keyString.substring(1));
    }

    bool hasModuleMocks = globalObject->onLoadPlugins.hasVirtualModules();
    WTF::String resolved;
    if (hasModuleMocks) {
        const WTF::String lookupKey = queryOfFileURL.isNull() ? keyString : makeString(keyString, queryOfFileURL);
        if (auto resolvedString = globalObject->onLoadPlugins.resolveVirtualModule(lookupKey, referrerString)) {
            resolved = resolvedString.value();
        } else if (Bun::isBunTest && Bun::builtinModuleOfOriginalKey(keyString)) {
            resolved = keyString;
        }
    } else {
        ASSERT(!globalObject->onLoadPlugins.mustDoExpensiveRelativeLookup);
    }

    if (resolved.isNull() && !globalObject->onLoadPlugins.namespaces.isEmpty()) {
        if (auto colon = keyString.find(':'); colon != WTF::notFound && !(colon == 1 && isASCIIAlpha(keyString[0]))) {
            auto ns = keyString.left(colon);
            for (const auto& registered : globalObject->onLoadPlugins.namespaces) {
                if (registered == ns) {
                    keyZ.deref();
                    referrerZ.deref();
                    return Identifier::fromString(vm, keyString);
                }
            }
        }
    }

#if ENABLE(AOT)
    if (resolved.isNull() && Bun::hasCompiledModules() && (referrerString.isEmpty() || (!keyString.startsWith("./"_s) && !keyString.startsWith("../"_s))) && Bun::isCompiledModule(keyString)) {
        resolved = keyString;
    }
#endif

    if (resolved.isNull()) {
        BunString queryString = { BunStringTag::Empty, nullptr };
        Zig__GlobalObject__resolve(&res, globalObject, &keyZ, &referrerZ, &queryString);
        keyZ.deref();
        referrerZ.deref();
        if (!res.success) {
            auto scope = DECLARE_THROW_SCOPE(vm);
            throwException(scope, res.result.err, globalObject);
            return vm.propertyNames->emptyIdentifier;
        }
        resolved = res.result.value.toWTFString();
        res.result.value.deref();
        const auto keysOfFileURLs = [&]() -> auto& { return Bun::keysOfFileURLsOf(globalObject, Bun::moduleGraphOfLoader(globalObject, loader)); };
        const auto isInRegistry = [&] { return !!loader->registryEntry(Identifier::fromString(vm, resolved)); };
        if (!queryString.isEmpty()) {
            resolved = makeString(resolved, queryString.toWTFString(BunString::ZeroCopy));
            queryString.deref();
            // The registry has no entry yet for a module that is being fetched.
            if (auto& keys = keysOfFileURLs(); !keys.isEmpty() && loader) [[unlikely]] {
                auto found = keys.find(resolved);
                if (found != keys.end() && found->value.hasRun && !isInRegistry())
                    keys.remove(found);
            }
        } else if (!queryOfFileURL.isNull() && isAbsolutePath(resolved) && !isInExecutable(resolved)
#if ENABLE(AOT)
            && !Bun::isCompiledCommonJSModule(resolved)
#endif
        ) {
            unsigned pathLength = resolved.length();
            resolved = makeString(resolved, queryOfFileURL);
            if (loader && !isInRegistry())
                keysOfFileURLs().set(resolved, BunPlugin::OnLoad::KeyOfFileURL { .pathLength = pathLength });
        }
    } else {
        keyZ.deref();
        referrerZ.deref();
    }

    if (hasModuleMocks) [[unlikely]]
        resolved = Bun::packageImportKey(globalObject, resolved, referrerString, true);
    if (moduleMocksRun) [[unlikely]]
        resolved = Bun::keyOfImportWhileModuleMocksRun(globalObject, resolved, referrerString, true);
    JSC::Identifier result = Identifier::fromString(vm, resolved);
    if (hasModuleMocks) [[unlikely]] {
        auto scope = DECLARE_THROW_SCOPE(vm);
        Bun::evictModuleThatNothingFetches(globalObject, result);
        RETURN_IF_EXCEPTION(scope, vm.propertyNames->emptyIdentifier);
    }
#if ENABLE(AOT)
    if (Bun::hasCompiledModules()) [[unlikely]] {
        auto scope = DECLARE_THROW_SCOPE(vm);
        Bun::willResolveImport(globalObject, result.string(), referrer);
        RETURN_IF_EXCEPTION(scope, vm.propertyNames->emptyIdentifier);
    }
#endif
    return result;
}

JSC::JSPromise* GlobalObject::moduleLoaderImportModule(JSGlobalObject* jsGlobalObject,
    JSModuleLoader* loader,
    JSString* moduleNameValue,
    RefPtr<JSC::ScriptFetchParameters> parameters,
    const SourceOrigin& sourceOrigin,
    JSC::ModulePhase phase)
{
    auto* globalObject = static_cast<Zig::GlobalObject*>(jsGlobalObject);

    VM& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    {
        JSC::JSPromise* result = NodeVM::importModule(globalObject, moduleNameValue, parameters, sourceOrigin);
        RETURN_IF_EXCEPTION(scope, nullptr);
        if (result) {
            return result;
        }
    }

    JSC::Identifier resolvedIdentifier;

    WTF::String moduleName = moduleNameValue->value(globalObject);
    RETURN_IF_EXCEPTION(scope, nullptr);

    auto sourceURL = sourceOrigin.url();
    String sourceOriginStringHolder;
    int64_t referrerAsyncOrder = -1;
    if (sourceURL.isEmpty()) {
        sourceOriginStringHolder = String("."_s);
    } else if (sourceURL.protocolIsFile()) {
        sourceOriginStringHolder = sourceURL.fileSystemPath();
        auto query = sourceURL.queryWithLeadingQuestionMark();
        auto referrerKey = query.isEmpty()
            ? JSC::Identifier::fromString(vm, sourceOriginStringHolder)
            : JSC::Identifier::fromString(vm, makeString(sourceOriginStringHolder, query));
        referrerAsyncOrder = loader->asyncEvaluationOrderForKey(referrerKey);
    } else if (sourceURL.protocol() == "builtin"_s) {
        ASSERT(sourceURL.string().startsWith("builtin://"_s));
        sourceOriginStringHolder = sourceURL.string().substringSharingImpl(10 /* builtin:// */);
    } else {
        sourceOriginStringHolder = sourceURL.path().toString();
    }

    if (globalObject->onLoadPlugins.hasVirtualModules()) {
        WTF::String lookupName = moduleName;
        if (moduleName.startsWith("file://"_s)) {
            auto url = WTF::URL(moduleName);
            if (url.isValid() && !url.isEmpty()) {
                auto pathAndQuery = Bun::pathAndQueryOfFileURL(url);
                if (!pathAndQuery.isNull())
                    lookupName = pathAndQuery;
            }
        }
        if (auto resolution = globalObject->onLoadPlugins.resolveVirtualModule(lookupName, sourceURL.protocolIsFile() ? sourceOriginStringHolder : String())) {
            resolvedIdentifier = JSC::Identifier::fromString(vm, resolution.value());

            auto result = JSC::importModule(globalObject, resolvedIdentifier, JSC::Identifier(), parameters, nullptr, phase);
            if (scope.exception()) [[unlikely]] {
                return JSC::JSPromise::rejectedPromiseWithCaughtException(globalObject, scope);
            }
            return result;
        }
    }

#if ENABLE(AOT)
    if (Bun::hasCompiledModules() && sourceURL.isEmpty() && Bun::isCompiledModule(moduleName)) {
        resolvedIdentifier = JSC::Identifier::fromString(vm, moduleName);
    } else
#endif
    {
        ErrorableString resolved;
        memset(&resolved, 0, sizeof(resolved));

        BunString moduleNameZ;
        String moduleStringHolder;
        String queryOfFileURL;
        if (moduleName.startsWith("file://"_s)) {
            auto url = WTF::URL(moduleName);
            if (url.isValid() && !url.isEmpty()) {
                moduleStringHolder = url.fileSystemPath();
                if (!moduleStringHolder.isNull() && !url.query().isEmpty())
                    queryOfFileURL = url.queryWithLeadingQuestionMark().toString();
                else if (moduleStringHolder.isNull())
                    moduleStringHolder = Bun::pathAndQueryOfFileURL(url);
                moduleNameZ = Bun::toStringRef(moduleStringHolder);
            } else {
                moduleNameZ = Bun::toStringRef(moduleName);
            }
        } else {
            moduleNameZ = Bun::toStringRef(moduleName);
        }

        BunString queryString = { BunStringTag::Empty, nullptr };
        auto sourceOriginZ = Bun::toStringRef(sourceOriginStringHolder);

        Zig__GlobalObject__resolve(&resolved, globalObject, &moduleNameZ, &sourceOriginZ, &queryString);

        // If resolution failed, make sure it becomes a pending exception
        if (!resolved.success && !scope.exception()) [[unlikely]] {
            throwException(scope, resolved.result.err, globalObject);
        }

        // And convert that pending exception into a rejected promise.
        if (scope.exception()) [[unlikely]] {
            moduleNameZ.deref();
            sourceOriginZ.deref();

            return JSC::JSPromise::rejectedPromiseWithCaughtException(globalObject, scope);
        }

        WTF::String resolvedPath = resolved.result.value.toWTFString();
        resolved.result.value.deref();
        const auto keysOfFileURLs = [&]() -> auto& { return Bun::keysOfFileURLsOf(globalObject, Bun::moduleGraphOfLoader(globalObject, loader)); };
        const auto isInRegistry = [&] { return !!loader->registryEntry(JSC::Identifier::fromString(vm, resolvedPath)); };
        if (!queryString.isEmpty()) {
            resolvedPath = makeString(resolvedPath, queryString.toWTFString(BunString::ZeroCopy));
            queryString.deref();
            // The registry has no entry yet for a module that is being fetched.
            if (auto& keys = keysOfFileURLs(); !keys.isEmpty() && loader) [[unlikely]] {
                auto found = keys.find(resolvedPath);
                if (found != keys.end() && found->value.hasRun && !isInRegistry())
                    keys.remove(found);
            }
        } else if (!queryOfFileURL.isNull() && isAbsolutePath(resolvedPath) && !isInExecutable(resolvedPath)
#if ENABLE(AOT)
            && !Bun::isCompiledCommonJSModule(resolvedPath)
#endif
        ) {
            unsigned pathLength = resolvedPath.length();
            resolvedPath = makeString(resolvedPath, queryOfFileURL);
            if (loader && !isInRegistry())
                keysOfFileURLs().set(resolvedPath, BunPlugin::OnLoad::KeyOfFileURL { .pathLength = pathLength });
        }
        resolvedIdentifier = JSC::Identifier::fromString(vm, resolvedPath);

        moduleNameZ.deref();
        sourceOriginZ.deref();
    }

#if ENABLE(AOT)
    if (Bun::hasCompiledModules() && phase == JSC::ModulePhase::Evaluation) [[unlikely]] {
        Bun::willRequire(globalObject, moduleNameValue, JSC::AOT::LoadKind::Import);
        if (scope.exception()) [[unlikely]]
            return JSC::JSPromise::rejectedPromiseWithCaughtException(globalObject, scope);
        JSC::AOT::ModuleRequesterScope requesterScope(globalObject, Bun::requesterForUncompiledImportCall(sourceOriginStringHolder));
        JSC::JSPromise* imported = Bun::importCompiledModule(globalObject, resolvedIdentifier.string(), parameters.get(), referrerAsyncOrder);
        if (scope.exception()) [[unlikely]]
            return JSC::JSPromise::rejectedPromiseWithCaughtException(globalObject, scope);
        if (imported)
            return imported;
    }
#endif

    // The C++ module loader now extracts `with.type` into a
    // ScriptFetchParameters before calling this hook, so `parameters` is
    // already the parsed RefPtr (or null). Just forward it.
    auto result = loader->requestImportModuleForKey(globalObject, resolvedIdentifier,
        JSC::Identifier(), WTF::move(parameters), nullptr, phase, referrerAsyncOrder);
    if (scope.exception()) [[unlikely]] {
        return JSC::JSPromise::rejectedPromiseWithCaughtException(globalObject, scope);
    }

    ASSERT(result);
    return result;
}

static JSC::JSPromise* rejectedInternalPromise(JSC::JSGlobalObject* globalObject, JSC::JSValue value)
{
    auto& vm = JSC::getVM(globalObject);
    JSPromise* promise = JSPromise::create(vm, globalObject->promiseStructure());
    promise->rejectAsHandled(vm, value);
    return promise;
}

static JSC::JSPromise* resolvedInternalPromise(JSC::JSGlobalObject* globalObject, JSC::JSValue value)
{
    auto& vm = JSC::getVM(globalObject);
    JSPromise* promise = JSPromise::create(vm, globalObject->promiseStructure());
    promise->fulfill(vm, value);
    return promise;
}

JSC::JSPromise* GlobalObject::moduleLoaderFetch(JSGlobalObject* globalObject,
    JSModuleLoader* loader, JSValue key, const WTF::String& referrer,
    RefPtr<JSC::ScriptFetchParameters> parameters, RefPtr<JSC::ScriptFetcher>)
{
    auto& vm = JSC::getVM(globalObject);

    auto scope = DECLARE_THROW_SCOPE(vm);

    auto moduleKeyJS = key.toString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    WTF::String moduleKey = moduleKeyJS->value(globalObject);
    if (scope.exception()) [[unlikely]]
        return rejectedInternalPromise(globalObject, scope.exception()->value());

    if (moduleKey.endsWith(".node"_s)) {
        return rejectedInternalPromise(globalObject, createTypeError(globalObject, "To load Node-API modules, use require() or process.dlopen instead of import."_s));
    }

#if ENABLE(AOT)
    if (Bun::hasCompiledModules()) [[unlikely]] {
        bool hasImportAttributes = parameters && (parameters->type() != ScriptFetchParameters::Type::JavaScript || !parameters->attributes().isEmpty());
        JSC::AOT::ModuleRequesterScope requesterScope(globalObject, Bun::requesterForImporter(referrer));
        JSC::JSPromise* compiled = Bun::compiledModuleSource(static_cast<Zig::GlobalObject*>(globalObject), moduleKey, hasImportAttributes ? parameters.get() : nullptr, referrer);
        RETURN_IF_EXCEPTION(scope, nullptr);
        if (compiled)
            return compiled;
    }
#endif

    auto moduleKeyBun = Bun::toString(moduleKey);
    auto sourceString = String("undefined"_s);
    auto typeAttributeString = String();

    if (parameters) {
        if (parameters->type() == ScriptFetchParameters::Type::HostDefined) {
            typeAttributeString = parameters->hostDefinedImportType();
        } else if (parameters->type() == ScriptFetchParameters::Type::JSON) {
            typeAttributeString = "json"_s;
        } else if (parameters->type() == ScriptFetchParameters::Type::WebAssembly) {
            typeAttributeString = "webassembly"_s;
        }
    }

    auto source = Bun::toString(sourceString);
    auto typeAttribute = Bun::toString(typeAttributeString);
    ErrorableResolvedSource res;
    res.success = false;
    // zero-initialize entire result union. zeroed BunString has BunStringTag::Dead, and zeroed
    // EncodedJSValues are empty, which our code should be handling
    memset(&res.result, 0, sizeof res.result);

    // require(esm) needs the entire dependency graph to load without yielding
    // to microtasks. The async fetch path goes through Zig's transpiler thread
    // pool; route to the synchronous fetch instead so the returned promise is
    // already fulfilled and the loader keeps draining its private queue (see
    // JSModuleLoader::loadModuleSync / VM::m_synchronousModuleQueue).
    if (vm.m_synchronousModuleQueue) {
        JSValue result = Bun::fetchESMSourceCodeSync(
            static_cast<Zig::GlobalObject*>(globalObject),
            moduleKeyJS,
            &res,
            &moduleKeyBun,
            &source,
            typeAttributeString.isEmpty() ? nullptr : &typeAttribute);
        RETURN_IF_EXCEPTION(scope, rejectedInternalPromise(globalObject, scope.exception()->value()));
        if (auto* promise = dynamicDowncast<JSC::JSPromise>(result))
            return promise;
        if (result && result.inherits<JSC::JSSourceCode>())
            return resolvedInternalPromise(globalObject, result);
        return rejectedInternalPromise(globalObject, result ? result : JSC::jsUndefined());
    }

    JSValue result = Bun::fetchESMSourceCodeAsync(
        static_cast<Zig::GlobalObject*>(globalObject),
        moduleKeyJS,
        &res,
        &moduleKeyBun,
        &source,
        typeAttributeString.isEmpty() ? nullptr : &typeAttribute);

    RETURN_IF_EXCEPTION(scope, rejectedInternalPromise(globalObject, scope.exception()->value()));
    ASSERT(result);
    if (auto* promise = dynamicDowncast<JSC::JSPromise>(result)) {
        return promise;
    }
    return rejectedInternalPromise(globalObject, result);
}

JSC::JSObject* GlobalObject::moduleLoaderCreateImportMetaProperties(JSGlobalObject* globalObject,
    JSModuleLoader* loader,
    JSValue key,
    JSModuleRecord* record,
    RefPtr<JSC::ScriptFetcher>)
{
    auto* meta = Zig::ImportMetaObject::create(globalObject, key);
    if (record && Bun::isRecordOfCompiledModule(record))
        meta->isOfCompiledModule = true;
    return meta;
}

extern "C" bool WebWorker__isEntryModule(void*, EncodedJSValue);
extern "C" void WebWorker__onEntryEvaluated(void*);

JSC::JSValue GlobalObject::moduleLoaderEvaluate(JSGlobalObject* lexicalGlobalObject,
    JSModuleLoader* moduleLoader, JSValue key,
    JSValue moduleRecordValue, RefPtr<JSC::ScriptFetcher> scriptFetcher,
    JSValue sentValue, JSValue resumeMode)
{
    Zig::GlobalObject* globalObject = (lexicalGlobalObject && lexicalGlobalObject->inherits<Zig::GlobalObject>()) ? static_cast<Zig::GlobalObject*>(lexicalGlobalObject) : nullptr;
    if (!globalObject) {
        return moduleLoader->evaluateNonVirtual(lexicalGlobalObject, key, moduleRecordValue,
            WTF::move(scriptFetcher), sentValue, resumeMode);
    }

    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::JSValue result;
    if (auto* graph = Bun::moduleGraphOfLoader(globalObject, moduleLoader)) {
        Bun::ModuleGraphContextScope ctxScope(globalObject, graph);
        result = moduleLoader->evaluateNonVirtual(lexicalGlobalObject, key, moduleRecordValue,
            WTF::move(scriptFetcher), sentValue, resumeMode);
    } else {
        result = moduleLoader->evaluateNonVirtual(lexicalGlobalObject, key, moduleRecordValue,
            WTF::move(scriptFetcher), sentValue, resumeMode);
    }
    RETURN_IF_EXCEPTION(scope, result);
    scope.release();

    if (WebWorker__isEntryModule(globalObject->bunVM(), JSValue::encode(key))) {
        WebWorker__onEntryEvaluated(globalObject->bunVM());
    }
    return result;
}

extern "C" bool Bun__VM__specifierIsEvalEntryPoint(void*, EncodedJSValue);
extern "C" void Bun__VM__setEntryPointEvalResultESM(void*, EncodedJSValue);

JSC::JSValue EvalGlobalObject::moduleLoaderEvaluate(JSGlobalObject* lexicalGlobalObject,
    JSModuleLoader* moduleLoader, JSValue key,
    JSValue moduleRecordValue, RefPtr<JSC::ScriptFetcher> scriptFetcher,
    JSValue sentValue, JSValue resumeMode)
{
    Zig::GlobalObject* globalObject = uncheckedDowncast<Zig::GlobalObject>(lexicalGlobalObject);
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::JSValue result;
    if (auto* graph = Bun::moduleGraphOfLoader(globalObject, moduleLoader)) {
        Bun::ModuleGraphContextScope ctxScope(globalObject, graph);
        result = moduleLoader->evaluateNonVirtual(lexicalGlobalObject, key, moduleRecordValue,
            WTF::move(scriptFetcher), sentValue, resumeMode);
    } else {
        result = moduleLoader->evaluateNonVirtual(lexicalGlobalObject, key, moduleRecordValue,
            WTF::move(scriptFetcher), sentValue, resumeMode);
    }
    // The new C++ loader propagates the module body's throw out of
    // evaluateNonVirtual; the old JS-side ModuleLoader.js swallowed it before
    // dispatching here. Don't call back into Zig (which opens an
    // ExceptionValidationScope) with an exception still pending.
    RETURN_IF_EXCEPTION(scope, result);

    if (Bun__VM__specifierIsEvalEntryPoint(globalObject->bunVM(), JSValue::encode(key))) {
        // For a module with top-level `await`, JSC compiles the body as a
        // generator and the first call into evaluate() yields the awaited
        // value — NOT the module's final completion value. If we captured
        // that yielded value here, `bun -p '(await 1) + 1'` would print `1`
        // instead of `2`. The resume path (asyncModuleExecutionResume in
        // WebKit) calls module->evaluate() directly and bypasses this hook,
        // so we can't rely on a later call to overwrite the captured value.
        //
        // Instead, when the module yielded, capture the async capability's
        // promise. Its resolution value is the module's final completion
        // value; the --print loop in bun.js.zig already unwraps promises
        // via asAnyPromise + Bun__onResolveEntryPointResult.
        JSC::JSValue valueToStore = result;
        if (auto* moduleRecord = dynamicDowncast<JSC::AbstractModuleRecord>(moduleRecordValue)) {
            JSC::JSValue state = moduleRecord->internalField(JSC::AbstractModuleRecord::Field::State).get();
            bool moduleYielded = state.isNumber() && state.asNumber() != static_cast<int32_t>(JSC::JSGenerator::State::Executing);
            if (moduleYielded) {
                if (auto* capability = moduleRecord->asyncCapability())
                    valueToStore = capability;
            }
        }
        Bun__VM__setEntryPointEvalResultESM(globalObject->bunVM(), JSValue::encode(valueToStore));
    }

    return result;
}

extern "C" JSC::EncodedJSValue Zig__GlobalObject__getBodyStreamOrBytesForWasmStreaming(JSGlobalObject*, EncodedJSValue response, JSC::Wasm::StreamingCompiler* compiler);

extern "C" void JSC__Wasm__StreamingCompiler__addBytes(JSC::Wasm::StreamingCompiler* compiler, const uint8_t* spanPtr, size_t spanSize)
{
    compiler->addBytes(std::span(spanPtr, spanSize));
}

static void handleResponseOnStreamingAction(JSGlobalObject* lexicalGlobalObject, JSC::JSPromise* promise, JSC::JSValue source, JSC::Wasm::CompilerMode mode, JSC::JSObject* importObject, std::optional<JSC::WebAssemblyCompileOptions>&& compileOptions)
{
    auto globalObject = defaultGlobalObject(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSLockHolder locker(vm);

    auto sourceCode = makeSource("[wasm code]"_s, SourceOrigin(), SourceTaintedOrigin::Untainted);
    auto compiler = JSC::Wasm::StreamingCompiler::create(vm, mode, globalObject, promise, importObject, WTF::move(compileOptions), sourceCode);

    auto readableStreamMaybe = JSC::JSValue::decode(Zig__GlobalObject__getBodyStreamOrBytesForWasmStreaming(
        globalObject, JSC::JSValue::encode(source), compiler.ptr()));

    if (scope.exception()) [[unlikely]] {
        promise->rejectWithCaughtException(vm, scope);
        return;
    }

    // We were able to get the slice synchronously.
    if (readableStreamMaybe.isNull()) {
        compiler->finalize(globalObject);
        if (scope.exception()) [[unlikely]]
            promise->rejectWithCaughtException(vm, scope);
        return;
    }

    auto wrapper = WebCore::toJSNewlyCreated(globalObject, globalObject, WTF::move(compiler));
    auto builtin = globalObject->wasmStreamingConsumeStreamFunction();
    auto callData = JSC::getCallData(builtin);
    MarkedArgumentBuffer arguments;

    arguments.append(readableStreamMaybe);
    JSC::call(globalObject, builtin, callData, wrapper, arguments);
    if (scope.exception()) [[unlikely]]
        promise->rejectWithCaughtException(vm, scope);
}

void GlobalObject::compileStreaming(JSGlobalObject* globalObject, JSC::JSPromise* promise, JSC::JSValue source, std::optional<JSC::WebAssemblyCompileOptions>&& compileOptions)
{
    handleResponseOnStreamingAction(globalObject, promise, source, JSC::Wasm::CompilerMode::Validation, nullptr, WTF::move(compileOptions));
}

void GlobalObject::instantiateStreaming(JSGlobalObject* globalObject, JSC::JSPromise* promise, JSC::JSValue source, JSC::JSObject* importObject, std::optional<JSC::WebAssemblyCompileOptions>&& compileOptions)
{
    handleResponseOnStreamingAction(globalObject, promise, source, JSC::Wasm::CompilerMode::FullCompile, importObject, WTF::move(compileOptions));
}

GlobalObject::PromiseFunctions GlobalObject::promiseHandlerID(Zig::FFIFunction handler)
{
    if (handler == BunServe__onResolvePlugins) {
        return GlobalObject::PromiseFunctions::BunServe__Plugins__onResolve;
    } else if (handler == BunServe__onRejectPlugins) {
        return GlobalObject::PromiseFunctions::BunServe__Plugins__onReject;
    } else if (handler == Bun__HTTPRequestContext__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onReject;
    } else if (handler == Bun__HTTPRequestContext__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onRejectStream;
    } else if (handler == Bun__HTTPRequestContext__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onResolve;
    } else if (handler == Bun__HTTPRequestContext__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onResolveStream;
    } else if (handler == Bun__HTTPRequestContext__onDiscardResponseResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onDiscardResponseResolve;
    } else if (handler == Bun__HTTPRequestContext__onDiscardResponseReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContext__onDiscardResponseReject;
    } else if (handler == Bun__HTTPRequestContextTLS__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextTLS__onReject;
    } else if (handler == Bun__HTTPRequestContextTLS__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextTLS__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextTLS__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextTLS__onResolve;
    } else if (handler == Bun__HTTPRequestContextTLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextTLS__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebug__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebug__onReject;
    } else if (handler == Bun__HTTPRequestContextDebug__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebug__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextDebug__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebug__onResolve;
    } else if (handler == Bun__HTTPRequestContextDebug__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebug__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onReject;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onResolve;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugTLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugTLS__onResolveStream;
    } else if (handler == jsFunctionOnLoadObjectResultResolve) {
        return GlobalObject::PromiseFunctions::jsFunctionOnLoadObjectResultResolve;
    } else if (handler == jsFunctionOnLoadObjectResultReject) {
        return GlobalObject::PromiseFunctions::jsFunctionOnLoadObjectResultReject;
    } else if (handler == jsFunctionMockModuleFactoryResolve) {
        return GlobalObject::PromiseFunctions::jsFunctionMockModuleFactoryResolve;
    } else if (handler == jsFunctionMockModuleFactoryReject) {
        return GlobalObject::PromiseFunctions::jsFunctionMockModuleFactoryReject;
#if ENABLE(AOT)
    } else if (handler == jsFunctionCompiledFactorySettled) {
        return GlobalObject::PromiseFunctions::jsFunctionCompiledFactorySettled;
    } else if (handler == jsFunctionCompiledFactoryFailed) {
        return GlobalObject::PromiseFunctions::jsFunctionCompiledFactoryFailed;
    } else if (handler == jsFunctionDecideFailureRetention) {
        return GlobalObject::PromiseFunctions::jsFunctionDecideFailureRetention;
    } else if (handler == jsFunctionSettleReplacedFactory) {
        return GlobalObject::PromiseFunctions::jsFunctionSettleReplacedFactory;
#endif
    } else if (handler == Bun__TestScope__Describe2__bunTestThen) {
        return GlobalObject::PromiseFunctions::Bun__TestScope__Describe2__bunTestThen;
    } else if (handler == Bun__TestScope__Describe2__bunTestCatch) {
        return GlobalObject::PromiseFunctions::Bun__TestScope__Describe2__bunTestCatch;
    } else if (handler == Bun__BodyValueBufferer__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__BodyValueBufferer__onResolveStream;
    } else if (handler == Bun__BodyValueBufferer__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__BodyValueBufferer__onRejectStream;
    } else if (handler == Bun__onResolveEntryPointResult) {
        return GlobalObject::PromiseFunctions::Bun__onResolveEntryPointResult;
    } else if (handler == Bun__onRejectEntryPointResult) {
        return GlobalObject::PromiseFunctions::Bun__onRejectEntryPointResult;
    } else if (handler == Bun__onResolvePreload) {
        return GlobalObject::PromiseFunctions::Bun__onResolvePreload;
    } else if (handler == Bun__onRejectPreload) {
        return GlobalObject::PromiseFunctions::Bun__onRejectPreload;
    } else if (handler == Bun__NodeHTTPRequest__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__NodeHTTPRequest__onResolve;
    } else if (handler == Bun__NodeHTTPRequest__onReject) {
        return GlobalObject::PromiseFunctions::Bun__NodeHTTPRequest__onReject;
    } else if (handler == Bun__FileStreamWrapper__onResolveRequestStream) {
        return GlobalObject::PromiseFunctions::Bun__FileStreamWrapper__onResolveRequestStream;
    } else if (handler == Bun__FileStreamWrapper__onRejectRequestStream) {
        return GlobalObject::PromiseFunctions::Bun__FileStreamWrapper__onRejectRequestStream;
    } else if (handler == Bun__FileSink__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__FileSink__onResolveStream;
    } else if (handler == Bun__FileSink__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__FileSink__onRejectStream;
    } else if (handler == Bun__CronJob__onPromiseResolve) {
        return GlobalObject::PromiseFunctions::Bun__CronJob__onPromiseResolve;
    } else if (handler == Bun__CronJob__onPromiseReject) {
        return GlobalObject::PromiseFunctions::Bun__CronJob__onPromiseReject;
    } else if (handler == Bun__HTTPRequestContextH3__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH3__onReject;
    } else if (handler == Bun__HTTPRequestContextH3__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH3__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextH3__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH3__onResolve;
    } else if (handler == Bun__HTTPRequestContextH3__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH3__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextH2__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2__onReject;
    } else if (handler == Bun__HTTPRequestContextH2__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextH2__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2__onResolve;
    } else if (handler == Bun__HTTPRequestContextH2__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextH2TLS__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2TLS__onReject;
    } else if (handler == Bun__HTTPRequestContextH2TLS__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2TLS__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextH2TLS__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2TLS__onResolve;
    } else if (handler == Bun__HTTPRequestContextH2TLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextH2TLS__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugH2__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2__onReject;
    } else if (handler == Bun__HTTPRequestContextDebugH2__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextDebugH2__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2__onResolve;
    } else if (handler == Bun__HTTPRequestContextDebugH2__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugH2TLS__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2TLS__onReject;
    } else if (handler == Bun__HTTPRequestContextDebugH2TLS__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2TLS__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextDebugH2TLS__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2TLS__onResolve;
    } else if (handler == Bun__HTTPRequestContextDebugH2TLS__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH2TLS__onResolveStream;
    } else if (handler == Bun__HTTPRequestContextDebugH3__onReject) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH3__onReject;
    } else if (handler == Bun__HTTPRequestContextDebugH3__onRejectStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH3__onRejectStream;
    } else if (handler == Bun__HTTPRequestContextDebugH3__onResolve) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH3__onResolve;
    } else if (handler == Bun__HTTPRequestContextDebugH3__onResolveStream) {
        return GlobalObject::PromiseFunctions::Bun__HTTPRequestContextDebugH3__onResolveStream;
    } else if (handler == Bun__HTMLRewriterBufferOutputSink__onResolveInputStream) {
        return GlobalObject::PromiseFunctions::Bun__HTMLRewriterBufferOutputSink__onResolveInputStream;
    } else if (handler == Bun__HTMLRewriterBufferOutputSink__onRejectInputStream) {
        return GlobalObject::PromiseFunctions::Bun__HTMLRewriterBufferOutputSink__onRejectInputStream;
    } else if (handler == Bun__FetchRequestBodySink__onDirectPullResolve) {
        return GlobalObject::PromiseFunctions::Bun__FetchRequestBodySink__onDirectPullResolve;
    } else if (handler == Bun__FetchRequestBodySink__onDirectPullReject) {
        return GlobalObject::PromiseFunctions::Bun__FetchRequestBodySink__onDirectPullReject;
    } else {
        RELEASE_ASSERT_NOT_REACHED();
    }
}

Ref<NapiEnv> GlobalObject::makeNapiEnv(const napi_module& mod)
{
    m_napiEnvs.append(NapiEnv::create(this, mod));
    return m_napiEnvs.last();
}

napi_env GlobalObject::makeNapiEnvForFFI()
{
    auto out = makeNapiEnv(napi_module {
        .nm_version = 9,
        .nm_flags = 0,
        .nm_filename = "ffi://",
        .nm_register_func = nullptr,
        .nm_modname = "[ffi]",
        .nm_priv = nullptr,
        .reserved = {},
    });
    return &out.leakRef();
}

bool GlobalObject::hasNapiFinalizers() const
{
    for (const auto& env : m_napiEnvs) {
        if (env->hasFinalizers()) {
            return true;
        }
    }

    return false;
}

// `bun test --isolate`: the old global is about to be gcUnprotect()'d and
// collected, but its NapiEnvs may outlive it — GC-enqueued NapiFinalizerTasks
// hold Ref<NapiEnv> and run on the event loop while loading the *next* file.
// NapiEnv::m_globalObject is a raw pointer; Finalizer.run opens a
// NapiHandleScope through it, which writes m_currentNapiHandleScopeImpl on the
// dead old global and trips `ASSERT(isMarked(cell))` in
// Heap::addToRememberedSet (release: the concurrent marker later visits it and
// segfaults at offset 0x68/0xD0). Retarget every env to the new global and
// take ownership of the refs so ~GlobalObject on the old one doesn't drop
// them — the envs stay valid for late finalizers and for the process-exit
// cleanup hooks in rare_data.cleanup_hooks (which hold raw NapiEnv* in .ctx).
void GlobalObject::adoptNapiEnvsForTestIsolation(GlobalObject* oldGlobal)
{
    if (oldGlobal->m_napiEnvs.isEmpty())
        return;
    for (auto& env : oldGlobal->m_napiEnvs)
        env->retargetGlobalObject(this);
    // Ref<NapiEnv> is move-only; the rvalue appendVector overload moves each
    // element out, and we make the source explicitly empty afterwards so
    // ~GlobalObject on the old cell is a no-op here.
    m_napiEnvs.appendVector(std::exchange(oldGlobal->m_napiEnvs, {}));
}

void GlobalObject::setNodeWorkerEnvironmentData(JSMap* data) { m_nodeWorkerEnvironmentData.set(vm(), this, data); }

JSC::JSFunction* GlobalObject::utilInspectFunction()
{
    if (auto* fn = m_utilInspectFunction.get())
        return fn;

    auto& vm = this->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue internalUtilInspectValue = internalModuleRegistry()->requireId(this, vm, Bun::InternalModuleRegistry::Field::InternalUtilInspect);
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (!internalUtilInspectValue.isObject()) {
        throwTypeError(this, scope, "internal/util/inspect did not return an object"_s);
        return nullptr;
    }
    auto prop = internalUtilInspectValue.getObject()->getIfPropertyExists(this, Identifier::fromString(vm, "inspect"_s));
    RETURN_IF_EXCEPTION(scope, nullptr);
    auto* inspectFn = (prop.isCell() && prop.asCell()->inherits<JSC::JSFunction>()) ? static_cast<JSC::JSFunction*>(prop.asCell()) : nullptr;
    if (!inspectFn) {
        throwTypeError(this, scope, "util.inspect is not a function"_s);
        return nullptr;
    }
    m_utilInspectFunction.set(vm, this, inspectFn);
    return inspectFn;
}

JSC::JSFunction* GlobalObject::utilInspectStylizeColorFunction()
{
    if (auto* fn = m_utilInspectStylizeColorFunction.get())
        return fn;

    auto& vm = this->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::MarkedArgumentBuffer args;
    auto* inspectFn = utilInspectFunction();
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (!inspectFn)
        return nullptr;
    args.append(inspectFn);

    JSC::JSFunction* getStylize = JSC::JSFunction::create(vm, this, utilInspectGetStylizeWithColorCodeGenerator(vm), this);
    RETURN_IF_EXCEPTION(scope, nullptr);

    JSC::CallData callData = JSC::getCallData(getStylize);
    NakedPtr<JSC::Exception> returnedException = nullptr;
    auto result = JSC::profiledCall(this, ProfilingReason::API, getStylize, callData, jsNull(), args, returnedException);
    RETURN_IF_EXCEPTION(scope, nullptr);

    if (returnedException) {
        throwException(this, scope, returnedException.get());
        return nullptr;
    }
    RETURN_IF_EXCEPTION(scope, nullptr);

    auto* fn = (result.isCell() && result.asCell()->inherits<JSC::JSFunction>()) ? static_cast<JSC::JSFunction*>(result.asCell()) : nullptr;
    if (!fn)
        return nullptr;
    m_utilInspectStylizeColorFunction.set(vm, this, fn);
    return fn;
}

static bool isSuspendedOnOwnAwait(JSC::CyclicModuleRecord* record)
{
    return record->status() == JSC::CyclicModuleRecord::Status::EvaluatingAsync && record->hasTLA() && !record->pendingAsyncDependencies().value_or(0);
}

static bool isAwaitKeywordAt(WTF::StringView source, unsigned offset)
{
    static constexpr auto keyword = "await"_s;
    auto isIdentifierPart = [](char16_t character) {
        return isASCIIAlphanumeric(character) || character == '_' || character == '$' || !isASCII(character);
    };
    if (offset + keyword.length() > source.length() || source.substring(offset, keyword.length()) != WTF::StringView(keyword))
        return false;
    if (offset && isIdentifierPart(source[offset - 1]))
        return false;
    return offset + keyword.length() == source.length() || !isIdentifierPart(source[offset + keyword.length()]);
}

static unsigned resumePointBefore(JSC::CodeBlock* codeBlock, unsigned resume)
{
    unsigned previous = 0;
    const auto& table = codeBlock->unlinkedSwitchJumpTable(codeBlock->numberOfUnlinkedSwitchJumpTables() - 1);
    if (table.isList())
        return previous;
    for (int32_t offset : table.m_branchOffsets) {
        if (offset > 0 && static_cast<unsigned>(offset) < resume)
            previous = std::max(previous, static_cast<unsigned>(offset));
    }
    return previous;
}

static JSC::BytecodeIndex tlaBytecodeIndexOfSuspension(JSC::CodeBlock* codeBlock, JSC::JSValue stateValue)
{
    if (!stateValue.isInt32())
        return JSC::BytecodeIndex(0);
    int32_t state = stateValue.asInt32();
    size_t numberOfJumpTables = codeBlock->numberOfUnlinkedSwitchJumpTables();
    if (state <= 0 || !numberOfJumpTables)
        return JSC::BytecodeIndex(0);
    return JSC::BytecodeIndex(codeBlock->unlinkedSwitchJumpTable(numberOfJumpTables - 1).offsetForValue(state));
}

static bool positionOfAwait(JSC::JSGlobalObject* globalObject, JSC::CyclicModuleRecord* record, JSC::LineColumn& lineColumn, WTF::String& url)
{
    auto* moduleRecord = dynamicDowncast<JSC::JSModuleRecord>(record);
    if (!moduleRecord)
        return false;
    auto* executable = moduleRecord->getOrMakeExecutable(globalObject);
    JSC::CodeBlock* codeBlock = executable ? executable->codeBlock() : nullptr;
    if (!codeBlock)
        return false;
    auto resume = tlaBytecodeIndexOfSuspension(codeBlock, moduleRecord->internalField(JSC::AbstractModuleRecord::Field::State).get());
    if (!resume.offset() || resume.offset() >= codeBlock->instructions().size())
        return false;

    auto* provider = codeBlock->source().provider();
    WTF::StringView source = provider->source();
    auto expression = codeBlock->expressionInfoForBytecodeIndex(resume);
    unsigned start = expression.divot - expression.startOffset;
    unsigned end = expression.divot + expression.endOffset;
    if (expression.startOffset > expression.divot || end > source.length())
        return false;

    std::optional<unsigned> keyword;
    if (expression.instPC >= resumePointBefore(codeBlock, resume.offset())) {
        for (unsigned i = start; i-- && source[i] != '\n';) {
            if (isAwaitKeywordAt(source, i)) {
                keyword = i;
                break;
            }
        }
    }
    if (!keyword) {
        unsigned next = end;
        while (next < source.length() && (isASCIIWhitespace(source[next]) || source[next] == ';' || source[next] == ')' || source[next] == ','))
            next++;
        if (!isAwaitKeywordAt(source, next))
            return false;
        keyword = next;
    }

    lineColumn = { 1, 1 };
    for (unsigned i = 0; i < *keyword; i++) {
        if (source[i] == '\n') {
            lineColumn.line++;
            lineColumn.column = 1;
        } else
            lineColumn.column++;
    }
    Bun::computeLineColumnWithSourcemap(globalObject->vm(), provider, lineColumn, url);
    return true;
}

extern "C" __attribute__((minsize)) void Bun__forEachSuspendedTopLevelAwait(Zig::GlobalObject* globalObject, void* context, void (*callback)(void* context, const BunString* url, int32_t line, int32_t column))
{
    struct Suspended {
        int64_t order;
        String specifier;
        JSC::CyclicModuleRecord* record;
    };
    Vector<Suspended> modules;
    auto& vm = JSC::getVM(globalObject);
    auto* loader = globalObject->moduleLoader();
    for (auto& pair : loader->moduleMap()) {
        auto* record = pair.value->record() ? dynamicDowncast<JSC::CyclicModuleRecord>(pair.value->record()) : nullptr;
        if (record && isSuspendedOnOwnAwait(record)) {
            auto key = JSC::Identifier::fromUid(vm, pair.key.first);
            modules.append({ loader->asyncEvaluationOrderForKey(key), String(pair.key.first), record });
        }
    }
    std::stable_sort(modules.begin(), modules.end(), [](auto& a, auto& b) { return a.order < b.order; });
    for (auto& module : modules) {
        String url = module.specifier;
        JSC::LineColumn lineColumn {};
        if (!module.record || !positionOfAwait(globalObject, module.record, lineColumn, url))
            lineColumn = {};
        BunString bunURL = Bun::toString(url);
        callback(context, &bunURL, static_cast<int32_t>(lineColumn.line), static_cast<int32_t>(lineColumn.column));
    }
}

extern "C" void Zig__GlobalObject__destructOnExit(Zig::GlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    if (vm.entryScope) {
        // Exiting while running JavaScript code (e.g. `process.exit()`), so we can't destroy it
        // just now. Perhaps later in this case we can defer destruction to run later.
        return;
    }
    const auto identifier = vm.identifier();
    gcUnprotect(globalObject);
    globalObject = nullptr;
    vm.heap.collectNow(JSC::Sync, JSC::CollectionScope::Full);
    vm.derefSuppressingSaferCPPChecking();
    vm.derefSuppressingSaferCPPChecking();
    Bun::DLHandleMap::singleton().vmDestroyed(identifier);
}

#include "ZigGeneratedClasses+lazyStructureImpl.h"
#include "ZigGlobalObject.lut.h"

const JSC::ClassInfo GlobalObject::s_info = { "GlobalObject"_s, &Base::s_info, &bunGlobalObjectTable, nullptr,
    CREATE_METHOD_TABLE(GlobalObject) };

const JSC::ClassInfo NativeGlobals::s_info = { "NativeGlobals"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(NativeGlobals) };

bool NativeGlobals::getOwnPropertySlot(JSC::JSObject* object, JSC::JSGlobalObject* lexicalGlobalObject, JSC::PropertyName propertyName, JSC::PropertySlot& slot)
{
    if (Base::getOwnPropertySlot(object, lexicalGlobalObject, propertyName, slot))
        return true;

    const JSC::HashTableValue* entry = bunGlobalObjectTable.entry(propertyName);
    if (!entry)
        return false;

    auto& vm = JSC::getVM(lexicalGlobalObject);
    JSC::JSGlobalObject* globalObject = object->globalObject();
    char* fields = std::bit_cast<char*>(globalObject);
    JSValue value;
    if (entry->attributes() & PropertyAttribute::CellProperty)
        value = std::bit_cast<JSC::LazyCellProperty*>(fields + entry->lazyCellPropertyOffset())->get(globalObject);
    else if (entry->attributes() & PropertyAttribute::ClassStructure)
        value = std::bit_cast<JSC::LazyClassStructure*>(fields + entry->lazyClassStructureOffset())->constructor(globalObject);
    else if (entry->attributes() & PropertyAttribute::PropertyCallback)
        value = entry->lazyPropertyCallback()(vm, globalObject);
    else if (entry->attributes() & PropertyAttribute::Function)
        value = JSC::JSFunction::create(vm, globalObject, entry->functionLength(), String(propertyName.publicName()), entry->function(), JSC::ImplementationVisibility::Public, entry->intrinsic());
    if (!value)
        return false;

    object->putDirect(vm, propertyName, value, PropertyAttribute::DontDelete | PropertyAttribute::ReadOnly);
    return Base::getOwnPropertySlot(object, lexicalGlobalObject, propertyName, slot);
}

} // namespace Zig

JSC_DEFINE_HOST_FUNCTION(jsFunctionNotImplemented, (JSGlobalObject * leixcalGlobalObject, CallFrame* callFrame))
{
    auto& vm = JSC::getVM(leixcalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    return throwVMError(leixcalGlobalObject, scope, "Not implemented"_s);
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionCreateFunctionThatMasqueradesAsUndefined, (JSC::JSGlobalObject * leixcalGlobalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(leixcalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto name = callFrame->argument(0).toWTFString(leixcalGlobalObject);
    scope.assertNoException();
    auto count = callFrame->argument(1).toNumber(leixcalGlobalObject);
    scope.assertNoException();
    auto* func = InternalFunction::createFunctionThatMasqueradesAsUndefined(vm, leixcalGlobalObject, count, name, jsFunctionNotImplemented);
    return JSC::JSValue::encode(func);
}
