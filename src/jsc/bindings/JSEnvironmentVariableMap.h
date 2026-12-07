#pragma once

#include "root.h"
#include <wtf/HashMap.h>
#include <wtf/Lock.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/Vector.h>
#include <wtf/text/WTFString.h>

namespace Zig {
class GlobalObject;
}

namespace JSC {
class JSObject;
class JSValue;
class VM;
}

namespace Bun {

class SharedEnvStore final : public ThreadSafeRefCounted<SharedEnvStore> {
public:
    static Ref<SharedEnvStore> create()
    {
        return adoptRef(*new SharedEnvStore());
    }

    std::optional<WTF::String> get(const WTF::String& key)
    {
        Locker locker { m_lock };
        auto it = m_map.find(key);
        if (it == m_map.end())
            return std::nullopt;
        return it->value.isolatedCopy();
    }

    void set(const WTF::String& key, const WTF::String& value)
    {
        Locker locker { m_lock };
        m_map.set(key.isolatedCopy(), value.isolatedCopy());
    }

    bool remove(const WTF::String& key)
    {
        Locker locker { m_lock };
        return m_map.remove(key);
    }

    Vector<WTF::String> keys()
    {
        Locker locker { m_lock };
        Vector<WTF::String> result;
        result.reserveInitialCapacity(m_map.size());
        for (const auto& key : m_map.keys())
            result.append(key.isolatedCopy());
        return result;
    }

private:
    SharedEnvStore() = default;
    WTF::Lock m_lock;
    WTF::HashMap<WTF::String, WTF::String> m_map WTF_GUARDED_BY_LOCK(m_lock);
};

JSC::JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject);
JSC::JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject, WTF::HashMap<WTF::String, WTF::String>&& env);
JSC::JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject, Ref<SharedEnvStore>&& sharedStore);
void attachSharedEnvStore(JSC::JSObject* envObject, Ref<SharedEnvStore>&& sharedStore);

// Setting TZ must make *existing* Date instances recompute local time. JSC's DateCache
// reset only clears shared slots; live DateInstances keep their own cached fields
// that still match, so walk the heap and invalidate those.
void invalidateLiveDateInstanceCaches(JSC::VM&);

// The shared DateCache reset and invalidateLiveDateInstanceCaches() must travel
// together; every caller that changes the time zone override uses this instead.
void resetDateCachesAfterTimeZoneChange(JSC::VM&);

}
