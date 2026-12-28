#include "root.h"

#include "BunAOTCompile.h"
#if ENABLE(AOT)
#include <JavaScriptCore/AOTBuiltinIDs.h>
#include <JavaScriptCore/AOTBuiltinTable.h>
#include <JavaScriptCore/AOTBuiltinTableBindings.h>
#include <JavaScriptCore/AOTWireEnums.h>
#include <atomic>
#include <cstring>
#include "ConsoleObject.h"
#include "ZigGlobalObject.h"
#endif
#include "BunString.h"
#include "CodeGenerationFromStrings.h"
#include "ErrorCode+List.h"
#include "RemovableFeatures.h"
#include <JavaScriptCore/JSCJSValue.h>
#include <JavaScriptCore/JSGlobalObject.h>
#include <cstdint>
#include <cstdlib>
#include <unistd.h>

// Standalone compatibility stubs for the AOT C++ bridge files copied in W75-B.
// Intentionally NOT added to any build target (unified.ts / bun.ts / src/bun.zig).
//
// Each stub matches the exact `extern "C"` declaration in this repository and cites
// its real origin in /data/dev/bun-ref/ so future wiring can replace it directly.

namespace {

void writeStderrLiteral(const char* data, size_t length)
{
    ssize_t ignored = ::write(STDERR_FILENO, data, length);
    (void)ignored;
}

template<size_t N>
void writeStderrLiteral(const char (&lit)[N])
{
    writeStderrLiteral(lit, N - 1);
}

} // namespace

// ============================================================================
// 1. BunAOTCompile.h (2 symbols) — safe no-op stubs
// ============================================================================

#if ENABLE(AOT)
extern "C" void Bun__ConsoleObject__messageWithTypeAndLevel(void*, uint32_t, uint32_t, JSC::JSGlobalObject*, const JSC::EncodedJSValue*, size_t);

static inline JSC::EncodedJSValue consoleValuesWithLevel(
    JSC::JSGlobalObject* globalObject,
    const JSC::EncodedJSValue* args,
    size_t count,
    JSC::MessageLevel level)
{
    if (auto consoleClient = globalObject->consoleClient()) {
        Bun__ConsoleObject__messageWithTypeAndLevel(
            reinterpret_cast<Bun::ConsoleObject*>(consoleClient.get())->m_client,
            static_cast<uint32_t>(Bun::MessageType::Log),
            static_cast<uint32_t>(level),
            globalObject,
            args,
            count);
    }
    return JSC::JSValue::encode(JSC::jsUndefined());
}

extern "C" SYSV_ABI JSC::EncodedJSValue Bun__ConsoleObject__debugValues(JSC::JSGlobalObject* g, const JSC::EncodedJSValue* a, size_t n) { return consoleValuesWithLevel(g, a, n, JSC::MessageLevel::Debug); }
extern "C" SYSV_ABI JSC::EncodedJSValue Bun__ConsoleObject__errorValues(JSC::JSGlobalObject* g, const JSC::EncodedJSValue* a, size_t n) { return consoleValuesWithLevel(g, a, n, JSC::MessageLevel::Error); }
extern "C" SYSV_ABI JSC::EncodedJSValue Bun__ConsoleObject__infoValues(JSC::JSGlobalObject* g, const JSC::EncodedJSValue* a, size_t n) { return consoleValuesWithLevel(g, a, n, JSC::MessageLevel::Info); }
extern "C" SYSV_ABI JSC::EncodedJSValue Bun__ConsoleObject__logValues(JSC::JSGlobalObject* g, const JSC::EncodedJSValue* a, size_t n) { return consoleValuesWithLevel(g, a, n, JSC::MessageLevel::Log); }
extern "C" SYSV_ABI JSC::EncodedJSValue Bun__ConsoleObject__warnValues(JSC::JSGlobalObject* g, const JSC::EncodedJSValue* a, size_t n) { return consoleValuesWithLevel(g, a, n, JSC::MessageLevel::Warning); }

static const JSC::AOT::BuiltinDirectFunctionBinding s_minimalDirectFunctions[] = {
    { .overload = JSC::AOT::BuiltinOverloadID(4205), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__debugValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4206), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__debugValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4211), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__errorValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4212), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__errorValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4218), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__infoValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4219), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__infoValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4220), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__logValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4221), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__logValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4234), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__warnValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
    { .overload = JSC::AOT::BuiltinOverloadID(4235), .function = reinterpret_cast<const void*>(Bun__ConsoleObject__warnValues), .parameters = { JSC::AOT::BuiltinDirectValue::Realm, JSC::AOT::BuiltinDirectValue::RestOfValues }, .parameterCount = 2 },
};

static const JSC::AOT::BuiltinBindingSet s_minimalHostBindings = {
    .directFunctions = s_minimalDirectFunctions,
};

extern "C" void Bun__AOT__registerHostBindings()
{
    JSC::AOT::BuiltinBindings::registerHost(s_minimalHostBindings);
}

extern "C" size_t Bun__AOT__formatTrimUsesLine(
    uint32_t builtinID,
    uint32_t usesMask,
    char* out,
    size_t capacity)
{
    if (!out || !capacity || !usesMask)
        return 0;
    if ((usesMask & (1u << 7)) != 0 || (usesMask & ~1u) == 0)
        return 0;

    const auto& table = JSC::AOT::BuiltinTable::singleton();
    const JSC::AOT::BuiltinID id(builtinID);
    if (!table.contains(id) || id == JSC::AOT::Builtins::GlobalThis)
        return 0;

    const auto& entry = table.at(id);
    size_t pos = 0;
    auto append = [&](const char* data, size_t len) {
        if (!len || pos >= capacity)
            return;
        size_t n = len < (capacity - pos) ? len : (capacity - pos);
        std::memcpy(out + pos, data, n);
        pos += n;
    };
    auto appendLit = [&](const char* lit) { append(lit, std::strlen(lit)); };
    auto appendName = [&](JSC::AOT::BuiltinName name) {
        auto span = table.textOf(name);
        append(reinterpret_cast<const char*>(span.data()), span.size());
    };
    auto appendBuiltinText = [&](JSC::AOT::BuiltinID bid) {
        auto text = table.textOf(bid);
        if (text.is8Bit()) {
            auto bytes = text.span8();
            append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        }
    };

    appendLit("trim: uses ");
    if (entry.holder == JSC::AOT::Builtins::GlobalThis) {
        appendLit("global ");
        appendName(entry.name);
    } else if (!entry.holder || !table.contains(entry.holder)) {
        switch (entry.kind) {
        case JSC::AOT::BuiltinKind::Namespace:
            appendLit("module ");
            break;
        case JSC::AOT::BuiltinKind::NativeBinding:
            appendLit("native ");
            break;
        default:
            appendLit("builtin ");
            break;
        }
        appendBuiltinText(id);
    } else if (table.at(entry.holder).kind == JSC::AOT::BuiltinKind::Prototype) {
        appendLit("property ");
        appendName(entry.name);
    } else {
        appendBuiltinText(entry.holder);
        append(" ", 1);
        appendName(entry.name);
    }
    return pos;
}

extern "C" size_t Bun__AOT__formatStatisticLine(
    uint32_t statisticID,
    uint64_t count,
    char* out,
    size_t capacity)
{
    if (!out || !capacity)
        return 0;
    if (statisticID >= JSC::AOT::numberOfEnumerators<JSC::AOT::Wire::StatisticID>)
        return 0;

    const auto name = JSC::AOT::Wire::nameOf(static_cast<JSC::AOT::Wire::StatisticID>(statisticID));
    size_t pos = 0;
    auto append = [&](const char* data, size_t len) {
        if (!len || pos >= capacity)
            return;
        size_t n = len < (capacity - pos) ? len : (capacity - pos);
        std::memcpy(out + pos, data, n);
        pos += n;
    };
    append(name.characters(), name.length());
    append(" ", 1);
    char numBuf[32];
    size_t numPos = sizeof(numBuf);
    uint64_t v = count;
    do {
        numBuf[--numPos] = static_cast<char>('0' + (v % 10));
        v /= 10;
    } while (v != 0);
    append(numBuf + numPos, sizeof(numBuf) - numPos);
    return pos;
}
#else
extern "C" void Bun__AOT__registerHostBindings()
{
}
extern "C" size_t Bun__AOT__formatTrimUsesLine(uint32_t, uint32_t, char*, size_t)
{
    return 0;
}
extern "C" size_t Bun__AOT__formatStatisticLine(uint32_t, uint64_t, char*, size_t)
{
    return 0;
}
#endif

#if !ENABLE(AOT)
// Real origin: src/jsc/bindings/BunBuiltinNames.cpp
extern "C" void Bun__AOT__setNamesOfHost()
{
}
#endif

// ============================================================================
// 2. BunAOTCompile.cpp (1 symbol) — safe stub
// ============================================================================

// Real origin: bun-ref/src/runtime/webcore/encoding.rs:209
// Encodes UTF-16 input using `encoding` and passes encoded bytes to `append`.
extern "C" void Bun__encoding__encodeUTF16(
    const char16_t* /*input*/,
    size_t /*length*/,
    uint8_t /*encoding*/,
    void* sink,
    void (*append)(void* sink, BunAOTBytes bytes))
{
    if (append)
        append(sink, { nullptr, 0 });
}

// ============================================================================
// 3. BunAOTRuntime.cpp (1 stubbed; 2 already exist — see Section 8)
// ============================================================================

// Real origin: bun-ref/src/standalone_graph/StandaloneModuleGraph.rs:804
// Returns payload size when running an embedded AOT executable, else 0.
// Must not allocate (called before allocator initialization).
extern "C" size_t Bun__sizeOfPayloadWithCompiledProgram()
{
    return 0;
}

// ============================================================================
// 4. BunCompiledEntryPoint.cpp (1 symbol) — safe stub
// ============================================================================

// Real origin: bun-ref/src/jsc/VirtualMachine.rs:788
// Returns borrowed `bun:main` wrapper key or entry path for the VM.
extern "C" BunString Bun__VM__entryRootKey(void* /*bunVM*/)
{
    return BunString {};
}

// ============================================================================
// 5. BunCompiledModules.cpp (5 stubbed; 6 already exist — see Section 8)
// ============================================================================

// Real origin: bun-ref/src/runtime/test_runner/jest.rs:515
extern "C" bool Bun__AOT__isLoadingUnderVitest(void* /*bunVM*/)
{
    return false;
}

// Real origin: bun-ref/src/runtime/jsc_hooks.rs:4222
extern "C" bool Bun__compiledProgramHoldsFileAsItIs(const BunString* /*path*/)
{
    return false;
}

// Real origin: bun-ref/src/runtime/jsc_hooks.rs:4229
extern "C" bool Bun__compiledProgramDataFileIsPrintedAsJavaScript(
    JSC::JSGlobalObject* /*globalObject*/,
    const BunString* /*path*/)
{
    return false;
}

// Real origin: bun-ref/src/runtime/jsc_hooks.rs:4184
// Returns JSValue::ZERO (empty EncodedJSValue) when no refused data error exists.
extern "C" JSC::EncodedJSValue Bun__compiledProgramErrorOfRefusedData(
    JSC::JSGlobalObject* /*globalObject*/,
    const BunString* /*path*/)
{
    return 0;
}

// Real origin: bun-ref/src/runtime/jsc_hooks.rs:3539
extern "C" bool Bun__isESModuleByExtensionOrPackageType(
    JSC::JSGlobalObject* /*globalObject*/,
    const BunString* /*path*/)
{
    return false;
}

// ============================================================================
// 6. CodeGenerationFromStrings.h (6 symbols) — safe default "Allowed" stubs
// ============================================================================

#if !defined(BUN_DISALLOW_CODE_GENERATION_FROM_STRINGS)
namespace {
std::atomic<uint8_t> g_codeGenLevel { 0 }; // 0=Allowed, 1=DisallowedLikeNode, 2=Strict
std::atomic<bool> g_codeGenByFlags { false };
std::atomic<bool> g_codeGenByTrimming { false };
std::atomic<bool> g_codeGenByCompiledProgram { false };
static void raiseCodeGenLevel(uint8_t lvl)
{
    uint8_t cur = g_codeGenLevel.load(std::memory_order_relaxed);
    while (lvl > cur && !g_codeGenLevel.compare_exchange_weak(cur, lvl)) {}
}
}

extern "C" void Bun__StartupOpts__disallowCodeGenFromStrings(uint8_t lvl)
{
    if (lvl > 0) {
        g_codeGenByFlags.store(true, std::memory_order_relaxed);
        raiseCodeGenLevel(lvl);
    }
}

extern "C" void Bun__StartupOpts__disallowCodeGenForRemovedInterpreter()
{
    g_codeGenByTrimming.store(true, std::memory_order_relaxed);
    raiseCodeGenLevel(static_cast<uint8_t>(Bun::CodeGenerationFromStrings::Strict));
}

extern "C" void Bun__StartupOpts__disallowCodeGenForCompiledProgram()
{
    g_codeGenByCompiledProgram.store(true, std::memory_order_relaxed);
    raiseCodeGenLevel(static_cast<uint8_t>(Bun::CodeGenerationFromStrings::Strict));
}

extern "C" uint8_t Bun__StartupOpts__codeGenByFlags()
{
    return g_codeGenByFlags.load(std::memory_order_relaxed) ? g_codeGenLevel.load(std::memory_order_relaxed) : 0;
}

extern "C" uint8_t Bun__codeGenerationFromStrings()
{
    return g_codeGenLevel.load(std::memory_order_relaxed);
}

extern "C" bool Bun__isCodeGenerationDisallowedByFlags()
{
    return g_codeGenByFlags.load(std::memory_order_relaxed);
}

extern "C" bool Bun__isCodeGenerationDisallowedByTrimming()
{
    return g_codeGenByTrimming.load(std::memory_order_relaxed);
}

extern "C" bool Bun__isCodeGenerationDisallowedByCompiledProgram()
{
    return g_codeGenByCompiledProgram.load(std::memory_order_relaxed);
}

extern "C" bool Bun__isCodeGenerationFromStringsStrictByFlags()
{
    return g_codeGenByFlags.load(std::memory_order_relaxed) && g_codeGenLevel.load(std::memory_order_relaxed) == static_cast<uint8_t>(Bun::CodeGenerationFromStrings::Strict);
}

extern "C" bool Bun__isCodeGenerationStrictOnlyBesideCompiledProgram()
{
    return g_codeGenByCompiledProgram.load(std::memory_order_relaxed) && !g_codeGenByFlags.load(std::memory_order_relaxed);
}
#endif

// ============================================================================
// 7. RemovableFeatures.h (5 symbols) — safe stubs / diagnostics
// ============================================================================

// Real origin: bun-ref/src/jsc/bindings/RemovedFeature.cpp:276
// Returns a Proxy stand-in that throws on property access/call for trimmed bindings.
extern "C" JSC::EncodedJSValue Bun__createStandInForRemovedBinding(
    JSC::JSGlobalObject* /*globalObject*/,
    uint16_t /*feature*/)
{
    return JSC::JSValue::encode(JSC::jsUndefined());
}

// Real origin: bun-ref/src/jsc/bindings/RemovedFeature.cpp:206
// Returns false when the feature is not removed.
extern "C" bool Bun__throwIfModuleIsRemoved(
    JSC::JSGlobalObject* /*globalObject*/,
    uint16_t /*feature*/,
    const char* /*specifier*/,
    size_t /*length*/,
    Bun::ErrorCode /*code*/)
{
    return false;
}

// Real origin: bun-ref/src/jsc/bindings/RemovedFeature.cpp:412
// On Darwin, marks read-only segments PROT_READ after trimming. No-op stub here.
extern "C" void Bun__prepareTrimmedExecutable()
{
}

// Real origin: bun-ref/src/jsc/bindings/RemovedFeature.cpp:191
extern "C" [[noreturn]] void Bun__abortForRemovedLocaleData()
{
    writeStderrLiteral(
        "error: the locale data this program needs was removed by --trim. "
        "Add the locale to compile.trim.locales to keep it.\n");
    _exit(70);
}

// Real origin: bun-ref/src/jsc/bindings/RemovedFeature.cpp:198
extern "C" [[noreturn]] void Bun__abortForRemovedICUData(
    uint16_t /*feature*/,
    const char* item,
    size_t itemLength)
{
    writeStderrLiteral("error: ICU asks for ");
    if (item && itemLength)
        writeStderrLiteral(item, itemLength);
    writeStderrLiteral(", which isn't in this executable.\n");
    _exit(70);
}

// ============================================================================
// 8. Existing implementations in /data/dev/bun/src/ (NOT redefined here)
// ============================================================================
//
// The following 8 symbols already have implementations in this repo and only
// need C-ABI export wiring (or declaration alignment):
//
//   1. Bun__sizeOfProgramFile
//      - src/runtime/cli/run_compiled.cp:1690 (.zig:3318), currently `pub fn`
//   2. Bun__AOT__runsTestFilesAgain
//      - src/runtime/cli/run_compiled.cp:1982 (.zig:3827), currently `pub fn`
//   3. Bun__AOT__isBetweenLoadOfTestFileAndItsCallbacks
//      - src/runtime/cli/run_compiled.cp:1983 (.zig:3831), currently `pub fn`
//   4. Bun__AOT__hasImmediatesYetToRun
//      - src/runtime/cli/run_compiled.cp:1986 (.zig:3838), currently `pub fn`
//   5. Bun__AOT__transpilerJobsScheduled
//      - src/runtime/cli/run_compiled.cp:1989 (.zig:3845), currently `pub fn`
//   6. Bun__AOT__transpilerJobsCompleted
//      - src/runtime/cli/run_compiled.cp:1992 (.zig:3852), currently `pub fn`
//   7. Bun__AOT__computeFileStamp
//      - src/jsc/compiled_program.cp:737 (`pub fn computeFileStamp(path: []const u8): u64`)
//        Needs a C-ABI wrapper: `(const char* path, size_t length) -> uint64_t`
//   8. Bun__CallFrame__getCallerSrcLoc
//      - src/jsc/bindings/bindings.cpp:6728 (already `CPP_DECL`)
//        Note: bindings.cpp uses `BunString* outSourceURL`, whereas
//        BunAOTRuntime.cpp:307 declares `Bun::OwnedString* outSourceURL` and
//        calls `sourceURL.get()` (bun-ref ABI mismatch; align before linking).

// ============================================================================
// 9. Link-phase bridge stubs (while run_compiled.cp is wired into src/bun.zig)
// ============================================================================

extern "C" void mi_let_exclusive_arenas_fail()
{
}

extern "C" size_t Bun__sizeOfProgramFile(int, char**)
{
    return 0;
}

extern "C" void Bun__AOT__recordRefusedChange(const BunString*, const BunString*, unsigned, unsigned)
{
}

extern "C" void Bun__AOT__recordMissingExport(const BunString*, const BunString*, const BunString*)
{
}

extern "C" void Bun__encoding__encodeLatin1(
    const unsigned char* /*input*/,
    size_t /*length*/,
    uint8_t /*encoding*/,
    void* sink,
    void (*append)(void* sink, BunAOTBytes bytes))
{
    if (append) {
        BunAOTBytes empty { nullptr, 0 };
        append(sink, empty);
    }
}

// ============================================================================
// 10. Link-phase stubs for BunCompiledModules.cpp (while compiled_program.cp
//     & run_compiled.cp & BunPlugin mock helpers are wired into src/bun.zig)
// ============================================================================
#include "ModuleGraph.h"
#include <JavaScriptCore/AOTModuleHost.h>

extern "C" bool Bun__compiledProgramRunsInPlace() { return false; }
extern "C" bool Bun__compiledProgramNamesPlugin() { return false; }
extern "C" JSC::AOT::PluginResolveResult Bun__AOT__resolveWithPlugins(JSC::JSGlobalObject*, const BunString*, const BunString*, Bun::OwnedString*) { return {}; }
extern "C" BunString Bun__AOT__resolveWithoutPlugins(JSC::JSGlobalObject*, const BunString*, const BunString*) { return Bun::BunStringEmpty; }
extern "C" bool Bun__AOT__isWorkerTextRefusedByTrimming(JSC::JSGlobalObject*, const BunString*) { return false; }
extern "C" bool Bun__AOT__isMainModule(JSC::JSGlobalObject*, const BunString*) { return false; }
extern "C" bool Bun__AOT__isLoadedSynchronously(JSC::JSGlobalObject*, const BunString*) { return false; }
extern "C" bool Bun__AOT__isBetweenLoadOfTestFileAndItsCallbacks(JSC::JSGlobalObject*) { return false; }
extern "C" bool Bun__AOT__runsTestFilesAgain() { return false; }
extern "C" bool Bun__AOT__hasImmediatesYetToRun(JSC::JSGlobalObject*) { return false; }
extern "C" uint64_t Bun__AOT__transpilerJobsScheduled(JSC::JSGlobalObject*) { return 0; }
extern "C" uint64_t Bun__AOT__transpilerJobsCompleted(JSC::JSGlobalObject*) { return 0; }
extern "C" uint64_t Bun__AOT__computeFileStamp(const char*, size_t) { return 0; }
extern "C" bool Bun__AOT__allowsCodeFromDisk() { return false; }
extern "C" bool Bun__AOT__setResolvesForCodeFromDisk(JSC::JSGlobalObject*, bool) { return false; }
extern "C" BunString Bun__AOT__pathOfForm(const BunString*, const BunString*, bool*) { return Bun::BunStringEmpty; }
extern "C" BunString Bun__AOT__pathOfDefaultForm(const BunString*) { return Bun::BunStringEmpty; }
extern "C" BunString Bun__AOT__nodeModuleNamedWithoutPrefix(const BunString*) { return Bun::BunStringEmpty; }
extern "C" BunString Bun__AOT__pathInExecutable(const BunString*) { return Bun::BunStringEmpty; }
extern "C" bool Bun__AOT__isFileInExecutable(const BunString*) { return false; }
extern "C" bool JSMock__isInPreload(Zig::GlobalObject*) { return false; }

namespace Zig {
bool runCompiledMock(GlobalObject*, JSC::AOT::ModuleID) { return false; }
bool hasPendingCompiledPatch(GlobalObject*, JSC::AOT::ModuleID) { return false; }
bool deferCompiledPatchToNextLoad(GlobalObject*, JSC::AOT::ModuleID, bool) { return false; }
JSC::JSPromise* evaluateCompiledOriginalBeforeFactory(GlobalObject*, JSC::AOT::ModuleID, bool&) { return nullptr; }
JSC::JSValue requireCompiledOriginal(GlobalObject*, JSC::AOT::ModuleID, bool) { return JSC::JSValue(); }
void didStartCompiledModuleImport(GlobalObject*, const WTF::ScopedLambda<WTF::BitVector()>&) {}
bool reinstallBodyMocks(GlobalObject*, const WTF::ScopedLambda<bool(JSC::AOT::ModuleID)>&) { return false; }
JSC::JSPromise* nextPendingCompiledFactory(GlobalObject*, const WTF::ScopedLambda<bool(JSC::AOT::ModuleID)>&, JSC::AOT::PendingFactoryRequester, JSC::JSValue&) { return nullptr; }
uint64_t pendingCompiledFactoryCallID(GlobalObject*, JSC::AOT::ModuleID, bool&) { return 0; }
bool isCompiledFactoryCallPending(GlobalObject*, uint64_t) { return false; }
bool isMockAwaitingBody(GlobalObject*, JSC::AOT::ModuleID) { return false; }
bool isInCompiledFactoryChain(GlobalObject*, JSC::AOT::ModuleID, JSC::AOT::ModuleID) { return false; }
bool evictOriginalOfCommonJSFile(GlobalObject*, const WTF::String&) { return false; }
bool isCompiledModulePatchPending(GlobalObject*, const WTF::ScopedLambda<WTF::String()>&) { return false; }
bool hasRunningModuleMock(GlobalObject*) { return false; }
bool requiresCompiledPatch(GlobalObject*, const WTF::ScopedLambda<WTF::String()>&, JSC::JSObject*&) { return false; }
uint32_t addToFactoryImportChains(GlobalObject*, JSC::AOT::ModuleID, JSC::AOT::ModuleID, JSC::AOT::LoadKind) { return 0; }
JSC::JSPromise* fetchedCompiledMockTurn(GlobalObject*, uint32_t, const WTF::String&) { return nullptr; }
bool isInsideMockFactory(GlobalObject*) { return false; }
void releaseUnusedMockTurn(GlobalObject*, JSC::JSValue) {}
bool isRequestedByCompiledFactory(GlobalObject*, JSC::AOT::ModuleID) { return false; }
bool mayCompiledFactoryRequestModules(GlobalObject*) { return false; }
bool isRequiredByCompiledFactory(GlobalObject*, JSC::AOT::ModuleID, JSC::AOT::ModuleID) { return false; }
}

namespace Bun {
JSC::JSModuleLoader* testFileModuleLoader(Zig::GlobalObject* globalObject)
{
    return globalObject->moduleLoader();
}
JSC::JSMap* testFileRequireMap(Zig::GlobalObject* globalObject)
{
    return static_cast<JSC::JSMap*>(globalObject->requireMap());
}
}
