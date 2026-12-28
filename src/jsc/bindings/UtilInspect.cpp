#include "root.h"
#include "headers.h"
#include "UtilInspect.h"
#include "JavaScriptCore/JSObject.h"
#include "JavaScriptCore/JSFunction.h"
#include "JavaScriptCore/JSString.h"
#include "JavaScriptCore/JSCJSValue.h"
#include "JavaScriptCore/JSGlobalObject.h"
#include "JavaScriptCore/PropertyNameArray.h"
#include "JavaScriptCore/Symbol.h"
#include "ZigGlobalObject.h"
#include "JavaScriptCore/ObjectConstructor.h"

namespace Bun {

using namespace JSC;

Structure* createUtilInspectOptionsStructure(VM& vm, JSC::JSGlobalObject* globalObject)
{
    Structure* structure = globalObject->structureCache().emptyObjectStructureForPrototype(globalObject, globalObject->objectPrototype(), 3);
    PropertyOffset offset;
    structure = Structure::addPropertyTransition(vm, structure, Identifier::fromString(vm, "stylize"_s), 0, offset);
    RELEASE_ASSERT(offset == 0);
    structure = Structure::addPropertyTransition(vm, structure, Identifier::fromString(vm, "depth"_s), 0, offset);
    RELEASE_ASSERT(offset == 1);
    structure = Structure::addPropertyTransition(vm, structure, Identifier::fromString(vm, "colors"_s), 0, offset);
    RELEASE_ASSERT(offset == 2);
    return structure;
}

JSObject* createInspectOptionsObject(VM& vm, Zig::GlobalObject* globalObject, unsigned max_depth, bool colors)
{
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSFunction* stylizeFn = colors ? globalObject->utilInspectStylizeColorFunction() : globalObject->utilInspectStylizeNoColorFunction();
    RETURN_IF_EXCEPTION(scope, nullptr);
    if (!stylizeFn) return nullptr;
    JSObject* options = JSC::constructEmptyObject(vm, globalObject->utilInspectOptionsStructure());
    options->putDirectOffset(vm, 0, stylizeFn);
    options->putDirectOffset(vm, 1, jsNumber(max_depth));
    options->putDirectOffset(vm, 2, jsBoolean(colors));
    return options;
}

extern "C" JSC::EncodedJSValue JSC__JSValue__callCustomInspectFunction(
    JSC::JSGlobalObject* lexicalGlobalObject,
    JSC::EncodedJSValue encodedFunctionValue,
    JSC::EncodedJSValue encodedThisValue,
    unsigned depth,
    unsigned max_depth,
    bool colors)
{
    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);
    JSValue functionToCall = JSValue::decode(encodedFunctionValue);
    JSValue thisValue = JSValue::decode(encodedThisValue);
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSObject* options = Bun::createInspectOptionsObject(vm, globalObject, max_depth, colors);
    RETURN_IF_EXCEPTION(scope, {});

    JSFunction* inspectFn = globalObject->utilInspectFunction();
    RETURN_IF_EXCEPTION(scope, {});
    auto callData = JSC::getCallData(functionToCall);
    MarkedArgumentBuffer arguments;
    arguments.append(jsNumber(depth));
    arguments.append(options);
    arguments.append(inspectFn);

    auto inspectRet = JSC::profiledCall(lexicalGlobalObject, ProfilingReason::API, functionToCall, callData, thisValue, arguments);
    RETURN_IF_EXCEPTION(scope, {});
    RELEASE_AND_RETURN(scope, JSValue::encode(inspectRet));
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionGetOwnNonIndexProperties, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (callFrame->argumentCount() < 1) [[unlikely]] {
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::constructEmptyArray(globalObject, nullptr, 0)));
    }

    JSValue value = callFrame->uncheckedArgument(0);
    JSObject* object = value.toObject(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    constexpr uint32_t ONLY_ENUMERABLE = 2;
    constexpr uint32_t SKIP_STRINGS = 8;
    constexpr uint32_t SKIP_SYMBOLS = 16;

    uint32_t filter = ONLY_ENUMERABLE;
    if (callFrame->argumentCount() >= 2) {
        JSValue filterValue = callFrame->uncheckedArgument(1);
        if (!filterValue.isUndefined()) {
            filter = filterValue.toUInt32(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
        }
    }

    const bool skipStrings = (filter & SKIP_STRINGS) != 0;
    const bool skipSymbols = (filter & SKIP_SYMBOLS) != 0;
    if (skipStrings && skipSymbols) {
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::constructEmptyArray(globalObject, nullptr, 0)));
    }

    const PropertyNameMode nameMode = skipStrings
        ? PropertyNameMode::Symbols
        : (skipSymbols ? PropertyNameMode::Strings : PropertyNameMode::StringsAndSymbols);
    const DontEnumPropertiesMode dontEnumMode = (filter & ONLY_ENUMERABLE) != 0
        ? DontEnumPropertiesMode::Exclude
        : DontEnumPropertiesMode::Include;

    if (object->hasNonReifiedStaticProperties()) [[unlikely]] {
        object->reifyAllStaticProperties(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
    }

    JSC::PropertyNameArrayBuilder propertyNames(vm, nameMode, PrivateSymbolMode::Exclude);
    const bool isProxy = object->type() == JSC::ProxyObjectType;
    if (isProxy) [[unlikely]] {
        object->methodTable()->getOwnPropertyNames(object, globalObject, propertyNames, dontEnumMode);
    } else {
        object->getOwnNonIndexPropertyNames(globalObject, propertyNames, dontEnumMode);
    }
    RETURN_IF_EXCEPTION(scope, {});

    JSC::JSArray* result = JSC::constructEmptyArray(globalObject, nullptr, isProxy ? 0 : propertyNames.size());
    RETURN_IF_EXCEPTION(scope, {});

    unsigned index = 0;
    for (const auto& ident : propertyNames) {
        if (isProxy && !ident.isSymbol() && JSC::parseIndex(ident).has_value())
            continue;
        JSValue key = ident.isSymbol()
            ? JSValue(JSC::Symbol::create(vm, static_cast<SymbolImpl&>(*ident.impl())))
            : JSValue(JSC::jsString(vm, ident.string()));
        result->putDirectIndex(globalObject, index++, key);
        RETURN_IF_EXCEPTION(scope, {});
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(result));
}

}
