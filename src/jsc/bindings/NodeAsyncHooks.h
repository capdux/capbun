#include "config.h"
#include "ZigGlobalObject.h"
#include <wtf/PlatformCallingConventions.h>

namespace Bun {

JSC_DECLARE_HOST_FUNCTION(jsCleanupLater);
JSC_DECLARE_HOST_FUNCTION(jsSetAsyncHooksEnabled);

inline void beginTrackingAsyncContexts(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    if (!vm.isAsyncContextTrackingEnabled())
        globalObject->setAsyncContextTrackingEnabled(true);
}

}
