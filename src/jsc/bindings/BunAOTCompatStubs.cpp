#include "root.h"

#include "BunAOTCompile.h"
#include <atomic>
#if ENABLE(AOT)
#include <JavaScriptCore/AOTBuiltinIDs.h>
#include <JavaScriptCore/AOTBuiltinTable.h>
#include <JavaScriptCore/AOTBuiltinTableBindings.h>
#include <JavaScriptCore/AOTWireEnums.h>
#include <cstring>
#include "ConsoleObject.h"
#include "ZigGlobalObject.h"
#endif
#include "BunString.h"
#include "BunCompiledModules.h"
#include "CodeGenerationFromStrings.h"
#include "ErrorCode+List.h"
#include "RemovableFeatures.h"
#include "isBuiltinModule.h"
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

extern "C" size_t Bun__AOT__formatBuiltinName(uint32_t builtinID, char* out, size_t capacity)
{
    if (!out || !capacity)
        return 0;
    const auto& table = JSC::AOT::BuiltinTable::singleton();
    const JSC::AOT::BuiltinID id(builtinID);
    if (!table.contains(id))
        return 0;
    auto text = table.textOf(id);
    if (!text.is8Bit())
        return 0;
    auto bytes = text.span8();
    size_t n = bytes.size() < capacity ? bytes.size() : capacity;
    std::memcpy(out, bytes.data(), n);
    return n;
}

extern "C" uint32_t Bun__AOT__builtinRootId(uint32_t builtinID)
{
    const auto& table = JSC::AOT::BuiltinTable::singleton();
    JSC::AOT::BuiltinID root(builtinID);
    if (!table.contains(root))
        return 0xFFFFFFFFu;
    for (int guard = 0; guard < 16; ++guard) {
        const auto& e = table.at(root);
        if (!e.holder || e.holder == JSC::AOT::Builtins::GlobalThis || !table.contains(e.holder))
            break;
        root = e.holder;
    }
    return static_cast<uint32_t>(root.index());
}

extern "C" size_t Bun__AOT__formatTrimUsesItem(uint32_t builtinID, char* out, size_t capacity)
{
    if (!out || !capacity)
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

    appendLit("aot: trim: uses ");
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

extern "C" size_t Bun__AOT__removableFeatureCount()
{
    return sizeof(Bun::removableFeatureTexts) / sizeof(Bun::removableFeatureTexts[0]);
}

extern "C" size_t Bun__AOT__formatRemovableFeature(size_t idx, uint16_t* outFeatureIndex, char* out, size_t capacity)
{
    const size_t count = sizeof(Bun::removableFeatureTexts) / sizeof(Bun::removableFeatureTexts[0]);
    if (idx >= count || !out || !capacity)
        return 0;
    const auto& entry = Bun::removableFeatureTexts[idx];
    if (outFeatureIndex)
        *outFeatureIndex = entry.index;
    size_t pos = 0;
    auto append = [&](const char* data, size_t len) {
        if (!len || pos >= capacity)
            return;
        size_t n = len < (capacity - pos) ? len : (capacity - pos);
        std::memcpy(out + pos, data, n);
        pos += n;
    };
    auto text = entry.text.span8();
    append(reinterpret_cast<const char*>(text.data()), text.size());
    if (!entry.trimFeatureName.isEmpty()) {
        append(" (", 2);
        auto tname = entry.trimFeatureName.span8();
        append(reinterpret_cast<const char*>(tname.data()), tname.size());
        append(")", 1);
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
extern "C" size_t Bun__AOT__formatTrimUsesLine(uint32_t, uint32_t, char*, size_t)
{
    return 0;
}
extern "C" size_t Bun__AOT__formatBuiltinName(uint32_t, char*, size_t)
{
    return 0;
}
extern "C" uint32_t Bun__AOT__builtinRootId(uint32_t)
{
    return 0xFFFFFFFFu;
}
extern "C" size_t Bun__AOT__formatTrimUsesItem(uint32_t, char*, size_t)
{
    return 0;
}
extern "C" size_t Bun__AOT__removableFeatureCount()
{
    return 0;
}
extern "C" size_t Bun__AOT__formatRemovableFeature(size_t, uint16_t*, char*, size_t)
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
// 2. BunAOTCompile.cpp — Bun__encoding__encodeUTF16 now exported by encoding.cp
// ============================================================================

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
// 4. BunCompiledEntryPoint.cpp — Bun__VM__entryRootKey now exported by VirtualMachine.cp
// ============================================================================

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
    const BunString* path)
{
    if (!path || path->tag == BunStringTag::Dead || path->tag == BunStringTag::Empty)
        return false;
    WTF::String str = path->toWTFString(BunString::ZeroCopy);
    if (str.endsWithIgnoringASCIICase(".mjs"_s) || str.endsWithIgnoringASCIICase(".mts"_s))
        return true;
    if (str.endsWithIgnoringASCIICase(".cjs"_s) || str.endsWithIgnoringASCIICase(".cts"_s))
        return false;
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

// ============================================================================
// 10. Runtime hooks & link-phase stubs for BunCompiledModules.cpp
// ============================================================================
#include "ModuleGraph.h"
#include <JavaScriptCore/AOTModuleHost.h>

extern "C" JSC::EncodedJSValue Bun__resolveSyncWithStrings(JSC::JSGlobalObject*, BunString* specifier, BunString* from, bool is_esm);
extern "C" void Bun__AOT__setPluginsSilent(bool areSilent);
extern "C" JSC::EncodedJSValue SYSV_ABI BunObject_getter_main(JSC::JSGlobalObject*);

namespace {
std::atomic<bool> g_compiledProgramRunsInPlace { false };
std::atomic<bool> g_aotAllowsCodeFromDisk { false };
}

extern "C" void Bun__AOT__setCompiledProgramRunsInPlace(bool v)
{
    g_compiledProgramRunsInPlace.store(v, std::memory_order_relaxed);
}
extern "C" bool Bun__compiledProgramRunsInPlace()
{
    return g_compiledProgramRunsInPlace.load(std::memory_order_relaxed);
}
extern "C" bool Bun__compiledProgramNamesPlugin() { return false; }

extern "C" BunString Bun__AOT__resolveWithoutPlugins(
    JSC::JSGlobalObject* globalObject,
    const BunString* name,
    const BunString* importer)
{
    if (!globalObject || !name || !importer)
        return BunString {};
    JSC::VM& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    BunString nameCopy = *name;
    BunString importerCopy = *importer;
    Bun__AOT__setPluginsSilent(true);
    JSC::JSValue resolved = JSC::JSValue::decode(Bun__resolveSyncWithStrings(globalObject, &nameCopy, &importerCopy, true));
    Bun__AOT__setPluginsSilent(false);
    if (scope.exception() || !resolved || !resolved.isString()) {
        (void)scope.tryClearException();
        return BunString {};
    }
    WTF::String str = resolved.toWTFString(globalObject);
    if (scope.exception()) {
        (void)scope.tryClearException();
        return BunString {};
    }
    return Bun::toStringRef(str);
}

extern "C" JSC::AOT::PluginResolveResult Bun__AOT__resolveWithPlugins(
    JSC::JSGlobalObject* globalObject,
    const BunString* name,
    const BunString* importer,
    Bun::OwnedString* resolvedWithoutPlugins)
{
    if (!globalObject || !name || !importer)
        return JSC::AOT::PluginResolveResult::Declined;
    JSC::VM& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    BunString nameCopy = *name;
    BunString importerCopy = *importer;
    JSC::JSValue withPlugins = JSC::JSValue::decode(Bun__resolveSyncWithStrings(globalObject, &nameCopy, &importerCopy, true));
    if (scope.exception()) {
        (void)scope.tryClearException();
        return JSC::AOT::PluginResolveResult::Threw;
    }
    if (!withPlugins || !withPlugins.isString())
        return JSC::AOT::PluginResolveResult::Declined;
    WTF::String answer = withPlugins.toWTFString(globalObject);
    if (scope.exception()) {
        (void)scope.tryClearException();
        return JSC::AOT::PluginResolveResult::Threw;
    }
    auto without = Bun::OwnedString::adopt(Bun__AOT__resolveWithoutPlugins(globalObject, name, importer));
    if (without.isDead())
        return JSC::AOT::PluginResolveResult::Resolved;
    bool same = without.get().toWTFString(BunString::ZeroCopy) == answer;
    if (resolvedWithoutPlugins)
        *resolvedWithoutPlugins = WTF::move(without);
    return same ? JSC::AOT::PluginResolveResult::Declined : JSC::AOT::PluginResolveResult::Resolved;
}

extern "C" bool Bun__AOT__isWorkerTextRefusedByTrimming(JSC::JSGlobalObject*, const BunString*) { return false; }

extern "C" bool Bun__AOT__isMainModule(JSC::JSGlobalObject* globalObject, const BunString* path)
{
    if (!globalObject || !path || path->tag == BunStringTag::Dead || path->tag == BunStringTag::Empty)
        return false;
    JSC::VM& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    JSC::JSValue mainVal = JSC::JSValue::decode(BunObject_getter_main(globalObject));
    if (scope.exception() || !mainVal || !mainVal.isString()) {
        (void)scope.tryClearException();
        return false;
    }
    WTF::String mainStr = mainVal.toWTFString(globalObject);
    if (scope.exception()) {
        (void)scope.tryClearException();
        return false;
    }
    return mainStr == path->toWTFString(BunString::ZeroCopy);
}

extern "C" bool Bun__AOT__isLoadedSynchronously(JSC::JSGlobalObject*, const BunString*) { return false; }
extern "C" bool Bun__AOT__isBetweenLoadOfTestFileAndItsCallbacks(JSC::JSGlobalObject*) { return false; }
extern "C" bool Bun__AOT__runsTestFilesAgain() { return false; }
extern "C" bool Bun__AOT__hasImmediatesYetToRun(JSC::JSGlobalObject*) { return false; }
extern "C" uint64_t Bun__AOT__transpilerJobsScheduled(JSC::JSGlobalObject*) { return 0; }
extern "C" uint64_t Bun__AOT__transpilerJobsCompleted(JSC::JSGlobalObject*) { return 0; }
extern "C" uint64_t Bun__AOT__computeFileStamp(const char*, size_t) { return 0; }
extern "C" void Bun__AOT__setAllowsCodeFromDisk(bool v)
{
    g_aotAllowsCodeFromDisk.store(v, std::memory_order_relaxed);
}
extern "C" bool Bun__AOT__allowsCodeFromDisk()
{
    return g_aotAllowsCodeFromDisk.load(std::memory_order_relaxed);
}
extern "C" bool Bun__AOT__setResolvesForCodeFromDisk(JSC::JSGlobalObject*, bool) { return false; }
extern "C" BunString Bun__AOT__pathOfForm(const BunString*, const BunString*, bool*) { return BunString {}; }
extern "C" BunString Bun__AOT__pathOfDefaultForm(const BunString*) { return BunString {}; }

extern "C" BunString Bun__AOT__nodeModuleNamedWithoutPrefix(const BunString* name)
{
    if (!name || name->tag == BunStringTag::Dead || name->tag == BunStringTag::Empty)
        return BunString {};
    WTF::String prefixed = Bun::isUnprefixedNodeBuiltin(name->toWTFString(BunString::ZeroCopy));
    if (prefixed.isNull())
        return BunString {};
    return Bun::toStringRef(prefixed);
}

extern "C" BunString Bun__AOT__pathInExecutable(const BunString*) { return BunString {}; }

extern "C" bool Bun__AOT__isFileInExecutable(const BunString* path)
{
    if (!path || path->tag == BunStringTag::Dead || path->tag == BunStringTag::Empty)
        return false;
    WTF::String str = path->toWTFString(BunString::ZeroCopy);
#if OS(WINDOWS)
    if (str.startsWith("B:/~BUN/"_s) || str.startsWith("B:\\~BUN\\"_s))
        return true;
#else
    if (str.startsWith("/$bunfs/"_s))
        return true;
#endif
#if ENABLE(AOT)
    return Bun::isCompiledModule(str);
#else
    return false;
#endif
}
extern "C" bool JSMock__isInPreload(Zig::GlobalObject*) { return false; }

namespace Bun {
JSC::JSModuleLoader* testFileModuleLoader(Zig::GlobalObject* globalObject)
{
    return globalObject->moduleLoader();
}
JSC::JSMap* testFileRequireMap(Zig::GlobalObject* globalObject)
{
    return static_cast<JSC::JSMap*>(globalObject->requireMap());
}
JSModuleGraph* testFileModuleGraph(Zig::GlobalObject*)
{
    return nullptr;
}
JSModuleGraph* moduleGraphOfLoader(JSC::JSGlobalObject*, JSC::JSModuleLoader*)
{
    return nullptr;
}
JSC::JSMap* requireMapOf(Zig::GlobalObject* g, JSModuleGraph*)
{
    return static_cast<JSC::JSMap*>(g->requireMap());
}
Zig::BunPlugin::OnLoad::KeysOfFileURLs& keysOfFileURLsOf(Zig::GlobalObject* g, JSModuleGraph*)
{
    return g->onLoadPlugins.keysOfFileURLs;
}
Zig::BunPlugin::OnLoad::AnswersForImports& answersForImportsOf(Zig::GlobalObject* g, JSModuleGraph*)
{
    return g->onLoadPlugins.answersForImports;
}
JSC::JSObject* createAsyncContextFrame(Zig::GlobalObject* globalObject, JSC::JSObject* storage, JSC::JSValue previous)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSObject* frame = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype(), 3);
    frame->putDirect(vm, JSC::Identifier::fromString(vm, "storage"_s), storage);
    frame->putDirect(vm, JSC::Identifier::fromString(vm, "value"_s), JSC::jsUndefined());
    frame->putDirect(vm, JSC::Identifier::fromString(vm, "prev"_s), previous);
    return frame;
}
}
