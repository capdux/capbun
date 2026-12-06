#include "root.h"
#include <wtf/HashMap.h>
#include <wtf/text/WTFString.h>

namespace Zig {
class GlobalObject;
}

namespace JSC {
class JSValue;
class VM;
}

namespace Bun {

JSC::JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject);
JSC::JSValue createEnvironmentVariablesMap(Zig::GlobalObject* globalObject, WTF::HashMap<WTF::String, WTF::String>&& env);

// Setting TZ must make *existing* Date instances recompute local time. JSC's DateCache
// reset only clears shared slots; live DateInstances keep their own cached fields
// that still match, so walk the heap and invalidate those.
void invalidateLiveDateInstanceCaches(JSC::VM&);

// The shared DateCache reset and invalidateLiveDateInstanceCaches() must travel
// together; every caller that changes the time zone override uses this instead.
void resetDateCachesAfterTimeZoneChange(JSC::VM&);

}
