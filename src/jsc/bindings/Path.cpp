#include "Path.h"
#include "root.h"
#include "headers.h"
#include "BunClientData.h"
#include "ZigGlobalObject.h"

#include <JavaScriptCore/JSFunction.h>
#include <JavaScriptCore/JSMicrotask.h>
#include <JavaScriptCore/ObjectConstructor.h>

#pragma mark - Node.js Path

namespace Zig {

static JSC::JSObject* createPath(JSC::JSGlobalObject* globalThis, bool isWindows);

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

using namespace JSC;

using PathFunction = JSC::EncodedJSValue (*SYSV_ABI)(JSGlobalObject*, bool, EncodedJSValue*, uint16_t len);

template<bool isWindows, PathFunction Function, unsigned maxArgs>
static inline JSC::EncodedJSValue createZigFunction(JSGlobalObject* globalObject, JSC::CallFrame* callFrame)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    MarkedArgumentBufferWithSize<8> args = MarkedArgumentBufferWithSize<8>();
    for (unsigned i = 0, size = callFrame->argumentCount(); i < size; ++i) {
        JSValue arg = callFrame->argument(i);
        // A String object can run user JS (Symbol.toPrimitive / toString) when
        // stringified; do it here so the resulting JSString is rooted in `args`
        // before the native side borrows characters from any argument.
        if constexpr (maxArgs > 0) {
            if (i < maxArgs && arg.isCell()) {
                const JSC::JSType type = arg.asCell()->type();
                if (type == JSC::StringObjectType || type == JSC::DerivedStringObjectType) {
                    arg = arg.toString(globalObject);
                    RETURN_IF_EXCEPTION(scope, {});
                }
            }
        }
        args.append(arg);
    }
    const auto result = Function(globalObject, isWindows, args.data(), args.size());
    RETURN_IF_EXCEPTION(scope, {});
    return result;
}

#define DEFINE_PATH_FUNCTION(jsFunctionName, Function, isWindows, maxArgs)               \
    JSC_DEFINE_HOST_FUNCTION(jsFunctionName,                                             \
        (JSC::JSGlobalObject * globalObject, JSC::CallFrame * callFrame))                \
    {                                                                                    \
        return createZigFunction<isWindows, Function, maxArgs>(globalObject, callFrame); \
    }

DEFINE_PATH_FUNCTION(jsFunctionPath_basenamePosix, Bun__Path__basename, false, 2)
DEFINE_PATH_FUNCTION(jsFunctionPath_dirnamePosix, Bun__Path__dirname, false, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_extnamePosix, Bun__Path__extname, false, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_formatPosix, Bun__Path__format, false, 0)
DEFINE_PATH_FUNCTION(jsFunctionPath_isAbsolutePosix, Bun__Path__isAbsolute, false, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_joinPosix, Bun__Path__join, false, ~0u)
DEFINE_PATH_FUNCTION(jsFunctionPath_normalizePosix, Bun__Path__normalize, false, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_parsePosix, Bun__Path__parse, false, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_relativePosix, Bun__Path__relative, false, 2)
DEFINE_PATH_FUNCTION(jsFunctionPath_resolvePosix, Bun__Path__resolve, false, ~0u)
DEFINE_PATH_FUNCTION(jsFunctionPath_toNamespacedPathPosix, Bun__Path__toNamespacedPath, false, 0)

DEFINE_PATH_FUNCTION(jsFunctionPath_basenameWindows, Bun__Path__basename, true, 2)
DEFINE_PATH_FUNCTION(jsFunctionPath_dirnameWindows, Bun__Path__dirname, true, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_extnameWindows, Bun__Path__extname, true, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_formatWindows, Bun__Path__format, true, 0)
DEFINE_PATH_FUNCTION(jsFunctionPath_isAbsoluteWindows, Bun__Path__isAbsolute, true, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_joinWindows, Bun__Path__join, true, ~0u)
DEFINE_PATH_FUNCTION(jsFunctionPath_normalizeWindows, Bun__Path__normalize, true, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_parseWindows, Bun__Path__parse, true, 1)
DEFINE_PATH_FUNCTION(jsFunctionPath_relativeWindows, Bun__Path__relative, true, 2)
DEFINE_PATH_FUNCTION(jsFunctionPath_resolveWindows, Bun__Path__resolve, true, ~0u)
DEFINE_PATH_FUNCTION(jsFunctionPath_toNamespacedPathWindows, Bun__Path__toNamespacedPath, true, 0)

static JSC::JSObject* createPath(JSGlobalObject* globalThis, bool isWindows)
{
    auto& vm = JSC::getVM(globalThis);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* path = JSC::constructEmptyObject(globalThis);
    RETURN_IF_EXCEPTION(scope, {});
    auto& builtinNames = WebCore::builtinNames(vm);

    if (!isWindows) {
        path->putDirectNativeFunction(vm, globalThis, builtinNames.basenamePublicName(), 1, jsFunctionPath_basenamePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.dirnamePublicName(), 1, jsFunctionPath_dirnamePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.extnamePublicName(), 1, jsFunctionPath_extnamePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.formatPublicName(), 1, jsFunctionPath_formatPosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.isAbsolutePublicName(), 1, jsFunctionPath_isAbsolutePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.joinPublicName(), 1, jsFunctionPath_joinPosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.normalizePublicName(), 1, jsFunctionPath_normalizePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.parsePublicName(), 1, jsFunctionPath_parsePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.relativePublicName(), 1, jsFunctionPath_relativePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.resolvePublicName(), 1, jsFunctionPath_resolvePosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.toNamespacedPathPublicName(), 1, jsFunctionPath_toNamespacedPathPosix, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
    } else {
        path->putDirectNativeFunction(vm, globalThis, builtinNames.basenamePublicName(), 1, jsFunctionPath_basenameWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.dirnamePublicName(), 1, jsFunctionPath_dirnameWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.extnamePublicName(), 1, jsFunctionPath_extnameWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.formatPublicName(), 1, jsFunctionPath_formatWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.isAbsolutePublicName(), 1, jsFunctionPath_isAbsoluteWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.joinPublicName(), 1, jsFunctionPath_joinWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.normalizePublicName(), 1, jsFunctionPath_normalizeWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.parsePublicName(), 1, jsFunctionPath_parseWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.relativePublicName(), 1, jsFunctionPath_relativeWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.resolvePublicName(), 1, jsFunctionPath_resolveWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
        path->putDirectNativeFunction(vm, globalThis, builtinNames.toNamespacedPathPublicName(), 1, jsFunctionPath_toNamespacedPathWindows, ImplementationVisibility::Public, Intrinsic::NoIntrinsic, 0);
    }

    return path;
}

} // namespace Zig

extern "C" JSC::EncodedJSValue PathParsedObject__create(
    JSC::JSGlobalObject* globalObject,
    JSC::EncodedJSValue root,
    JSC::EncodedJSValue dir,
    JSC::EncodedJSValue base,
    JSC::EncodedJSValue ext,
    JSC::EncodedJSValue name)
{
    auto* global = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    auto& vm = JSC::getVM(globalObject);
    JSC::JSObject* result = JSC::constructEmptyObject(vm, global->pathParsedObjectStructure());
    result->putDirectOffset(vm, 0, JSC::JSValue::decode(root));
    result->putDirectOffset(vm, 1, JSC::JSValue::decode(dir));
    result->putDirectOffset(vm, 2, JSC::JSValue::decode(base));
    result->putDirectOffset(vm, 3, JSC::JSValue::decode(ext));
    result->putDirectOffset(vm, 4, JSC::JSValue::decode(name));
    return JSC::JSValue::encode(result);
}

namespace Bun {

JSC::JSValue createNodePathBinding(Zig::GlobalObject* globalObject)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto binding = constructEmptyArray(globalObject, nullptr, 2);
    RETURN_IF_EXCEPTION(scope, {});
    binding->putDirectIndex(
        globalObject,
        (unsigned)0,
        Zig::createPath(globalObject, false));
    RETURN_IF_EXCEPTION(scope, {});
    binding->putDirectIndex(
        globalObject,
        (unsigned)1,
        Zig::createPath(globalObject, true));
    RETURN_IF_EXCEPTION(scope, {});
    return binding;
}

} // namespace Bun
