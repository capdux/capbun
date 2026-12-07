#include "ZigGlobalObject.h"
#include "_NativeModule.h"
#include <JavaScriptCore/CustomGetterSetter.h>
#include <JavaScriptCore/JSBoundFunction.h>
#include <JavaScriptCore/JSGlobalObject.h>
#include "BunProcess.h"

namespace Zig {

DEFINE_NATIVE_MODULE(NodeProcess)
{
    auto& vm = lexicalGlobalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);

    Bun::Process* process = globalObject->processObject();
    if (!process->staticPropertiesReified()) {
        process->reifyAllStaticProperties(globalObject);
        RETURN_IF_EXCEPTION(scope, );
    }

    PropertyNameArrayBuilder properties(vm, PropertyNameMode::Strings, PrivateSymbolMode::Exclude);
    process->getPropertyNames(globalObject, properties, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(scope, );

    exportNames.append(vm.propertyNames->defaultKeyword);
    exportValues.append(process);

    static const ASCIILiteral eventEmitterMethods[] = {
        "on"_s,
        "off"_s,
        "once"_s,
        "emit"_s,
        "addListener"_s,
        "removeListener"_s,
        "prependListener"_s,
        "prependOnceListener"_s,
        "removeAllListeners"_s,
        "listeners"_s,
        "rawListeners"_s,
        "listenerCount"_s,
        "eventNames"_s,
        "setMaxListeners"_s,
        "getMaxListeners"_s,
    };

    for (auto& entry : properties.releaseData()->propertyNameVector()) {
        if (entry == vm.propertyNames->defaultKeyword) {
            // skip because it's already on the default
            // export (the Process object itself)
            continue;
        }

        exportNames.append(entry);
        auto topExceptionScope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
        JSValue result = process->get(globalObject, entry);
        if (topExceptionScope.exception()) {
            result = jsUndefined();
            (void)topExceptionScope.tryClearException();
        } else if (result.isObject() && result.isCallable()) {
            bool isEventEmitterMethod = false;
            for (const auto& methodName : eventEmitterMethods) {
                if (entry == methodName) {
                    isEventEmitterMethod = true;
                    break;
                }
            }
            if (isEventEmitterMethod) {
                if (result.isObject()) {
                    auto* targetObj = result.getObject();
                    double length = 0;
                    JSValue lengthVal = result.get(globalObject, vm.propertyNames->length);
                    if (topExceptionScope.exception()) {
                        (void)topExceptionScope.tryClearException();
                    } else if (lengthVal.isNumber()) {
                        length = lengthVal.asNumber();
                    }
                    result = JSC::JSBoundFunction::create(
                        vm,
                        globalObject,
                        targetObj,
                        process,
                        JSC::ArgList(),
                        length,
                        JSC::jsString(vm, entry.string()),
                        JSC::makeSource(entry.string(), JSC::SourceOrigin(), JSC::SourceTaintedOrigin::Untainted));
                    if (topExceptionScope.exception()) {
                        result = jsUndefined();
                        (void)topExceptionScope.tryClearException();
                    }
                }
            }
        }

        exportValues.append(result);
    }
}

} // namespace Zig
