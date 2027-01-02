#include "IsolatedModuleCache.h"
#include "BunClientData.h"
#include "ModuleGraph.h"
#include "ModuleLoader.h"
#include "ZigGlobalObject.h"
#include "ZigSourceProvider.h"
#include "helpers.h"

namespace Bun {

bool IsolatedModuleCache::canUse(JSC::VM&, void* bunVM, const BunString* typeAttribute)
{
    if (!isBunTest)
        return false;
    if (!Bun__VM__useIsolationSourceProviderCache(bunVM))
        return false;
    if (typeAttribute && !typeAttribute->isEmpty())
        return false;
    return true;
}

extern "C" bool Bun__VM__isSourceFileUnchanged(void* bunVM, const BunString* key);
extern "C" bool Bun__VM__isTestEntryPoint(void* bunVM, const BunString* key);
extern "C" bool Bun__VM__hasGlobalsOfVitest(void* bunVM);

static uint64_t hashPluginContents(const CodeString& contents)
{
    auto view = Zig::toStringView(contents.string);
    uint64_t h = static_cast<uint64_t>(view.hash()) << 32;
    h ^= static_cast<uint64_t>(view.length()) << 8;
    h ^= static_cast<uint64_t>(contents.loader) << 1;
    if (!view.is8Bit())
        h ^= 1ULL << 31;
    return h | 1;
}

static uint64_t madeFromHash(JSC::VM& vm, const WTF::String& key, const CodeString* pluginContents)
{
    void* bunVM = WebCore::clientData(vm)->bunVM;
    uint64_t hash = pluginContents ? hashPluginContents(*pluginContents) : 0;
    // An entry point is transpiled differently from an import of the same file.
    BunString borrowedKey = Bun::toString(key);
    if (Bun__VM__isTestEntryPoint(bunVM, &borrowedKey))
        hash ^= 0x9e3779b97f4a7c15ULL;
    return Bun__VM__hasGlobalsOfVitest(bunVM) ? ~hash : hash;
}

Zig::SourceProvider* IsolatedModuleCache::lookup(JSC::VM& vm, const WTF::String& key, const CodeString* pluginContents)
{
    auto& cache = WebCore::clientData(vm)->isolationSourceProviderCache;
    auto it = cache.find(key);
    if (it == cache.end())
        return nullptr;
    auto& source = it->value;
    ASSERT(source.provider);
    auto* provider = static_cast<Zig::SourceProvider*>(source.provider.get());
    if (provider->m_madeFromHash != madeFromHash(vm, key, pluginContents))
        return nullptr;
    if (source.isModuleUnloaded && !pluginContents) [[unlikely]] {
        BunString borrowedKey = Bun::toString(key);
        if (!Bun__VM__isSourceFileUnchanged(WebCore::clientData(vm)->bunVM, &borrowedKey)) {
            cache.remove(it);
            return nullptr;
        }
        source.isModuleUnloaded = false;
    }
    return provider;
}

void IsolatedModuleCache::insert(JSC::VM& vm, const WTF::String& key, Zig::SourceProvider& provider, const CodeString* pluginContents)
{
    if (!isTagCacheable(static_cast<SyntheticModuleType>(provider.m_resolvedSource.tag)))
        return;
    provider.m_madeFromHash = madeFromHash(vm, key, pluginContents);
    WebCore::clientData(vm)->isolationSourceProviderCache.set(key, IsolatedSource { &provider });
}

void IsolatedModuleCache::insertIfAbsent(JSC::VM& vm, const WTF::String& key, Zig::SourceProvider& provider, const CodeString* pluginContents)
{
    if (!lookup(vm, key, pluginContents))
        insert(vm, key, provider, pluginContents);
}

void IsolatedModuleCache::didUnloadModule(JSC::VM& vm, const WTF::String& key)
{
    auto& cache = WebCore::clientData(vm)->isolationSourceProviderCache;
    if (auto it = cache.find(key); it != cache.end())
        it->value.isModuleUnloaded = true;
}

void IsolatedModuleCache::didUnloadAllModules(JSC::VM& vm)
{
    for (auto& source : WebCore::clientData(vm)->isolationSourceProviderCache.values())
        source.isModuleUnloaded = true;
}

void IsolatedModuleCache::didLoadInGraph(Zig::GlobalObject* globalObject, JSModuleGraph* graph, const WTF::String& key)
{
    // With --isolate=modules each test file has a graph of its own.
    if (graph && graph != testFileModuleGraph(globalObject))
        didUnloadModule(JSC::getVM(globalObject), key);
}

void IsolatedModuleCache::evict(JSC::VM& vm, const WTF::String& key)
{
    WebCore::clientData(vm)->isolationSourceProviderCache.remove(key);
}

void IsolatedModuleCache::clear(JSC::VM& vm)
{
    WebCore::clientData(vm)->isolationSourceProviderCache.clear();
}

// Test-only (bun:internal-for-testing). Returns the cached provider's
// JSC::SourceProviderSourceType name for a resolved specifier, or null when
// the key isn't cached. Lets tests assert that transpiled ESM enters the
// cache as BunTranspiledModule (module_info attached — record rebuilt without
// re-parsing) rather than a plain Module.
JSC_DEFINE_HOST_FUNCTION(jsFunctionIsolatedModuleCacheSourceType, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto key = callFrame->argument(0).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    auto* provider = IsolatedModuleCache::lookup(vm, key);
    if (!provider)
        return JSC::JSValue::encode(JSC::jsNull());
    switch (provider->sourceType()) {
    case JSC::SourceProviderSourceType::Program:
        return JSC::JSValue::encode(JSC::jsNontrivialString(vm, "Program"_s));
    case JSC::SourceProviderSourceType::Module:
        return JSC::JSValue::encode(JSC::jsNontrivialString(vm, "Module"_s));
    case JSC::SourceProviderSourceType::BunTranspiledModule:
        return JSC::JSValue::encode(JSC::jsNontrivialString(vm, "BunTranspiledModule"_s));
    default:
        // Unreachable today (isTagCacheable only admits JS-ish tags, whose
        // providers are Program/Module/BunTranspiledModule), but keep the
        // `string | null` contract if that ever widens.
        return JSC::JSValue::encode(JSC::jsNontrivialString(vm, "Unknown"_s));
    }
}

JSC::JSValue createIsolatedModuleCacheSourceTypeForTesting(Zig::GlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    return JSC::JSFunction::create(vm, globalObject, 1, "isolatedModuleCacheSourceType"_s, jsFunctionIsolatedModuleCacheSourceType, JSC::ImplementationVisibility::Public);
}

} // namespace Bun
