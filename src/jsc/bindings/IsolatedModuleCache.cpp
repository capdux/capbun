#include "IsolatedModuleCache.h"
#include "BunClientData.h"
#include "ModuleLoader.h"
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
    ASSERT(it->value);
    auto* provider = static_cast<Zig::SourceProvider*>(it->value.get());
    return provider->m_madeFromHash == madeFromHash(vm, key, pluginContents) ? provider : nullptr;
}

void IsolatedModuleCache::insert(JSC::VM& vm, const WTF::String& key, Zig::SourceProvider& provider, const CodeString* pluginContents)
{
    if (!isTagCacheable(static_cast<SyntheticModuleType>(provider.m_resolvedSource.tag)))
        return;
    provider.m_madeFromHash = madeFromHash(vm, key, pluginContents);
    WebCore::clientData(vm)->isolationSourceProviderCache.set(key, RefPtr<JSC::SourceProvider>(&provider));
}

void IsolatedModuleCache::insertIfAbsent(JSC::VM& vm, const WTF::String& key, Zig::SourceProvider& provider, const CodeString* pluginContents)
{
    if (!lookup(vm, key, pluginContents))
        insert(vm, key, provider, pluginContents);
}

void IsolatedModuleCache::evict(JSC::VM& vm, const WTF::String& key)
{
    WebCore::clientData(vm)->isolationSourceProviderCache.remove(key);
}

void IsolatedModuleCache::clear(JSC::VM& vm)
{
    WebCore::clientData(vm)->isolationSourceProviderCache.clear();
}

} // namespace Bun
