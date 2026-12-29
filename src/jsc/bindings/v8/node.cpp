#include "node.h"
#include "V8HandleScope.h"

#include "JavaScriptCore/ObjectConstructor.h"
#include "JSCommonJSModule.h"

#include "node/node_version.h"

static_assert(REPORTED_NODEJS_ABI_VERSION == NODE_MODULE_VERSION,
    "Bun's Node.js ABI version is not the same as in the reported version of Node.js");

using v8::Context;
using v8::HandleScope;
using v8::Isolate;
using v8::Local;
using v8::Object;
using v8::Value;

using JSC::JSObject;
using JSC::jsUndefined;
using JSC::JSValue;

namespace node {

void AddEnvironmentCleanupHook(v8::Isolate* isolate,
    void (*fun)(void* arg),
    void* arg)
{
    // TODO
}

void RemoveEnvironmentCleanupHook(v8::Isolate* isolate,
    void (*fun)(void* arg),
    void* arg)
{
    // TODO
}

void node_module_register(void* opaque_mod)
{
    auto* globalObject = defaultGlobalObject();
    auto* mod = reinterpret_cast<struct node_module*>(opaque_mod);
    globalObject->m_pendingV8Modules.append(mod);
    globalObject->napiModuleRegisterCallCount++;
}

void executePendingV8Module(Zig::GlobalObject* globalObject, node_module* mod, JSC::JSObject* object)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto keyStr = WTF::String::fromUTF8(mod->nm_modname);

    if (mod->nm_version != REPORTED_NODEJS_ABI_VERSION) {
        JSC::throwException(globalObject, scope,
            JSC::createError(globalObject,
                WTF::makeString("The module '"_s,
                    keyStr,
                    "' was compiled against a different Node.js ABI version using NODE_MODULE_VERSION "_s,
                    mod->nm_version,
                    ". This version of Bun requires NODE_MODULE_VERSION "_s,
                    REPORTED_NODEJS_ABI_VERSION,
                    ". Please try re-compiling or re-installing the module."_s)));
        return;
    }

    JSC::Strong<JSC::JSObject> strongExportsObject;
    if (!object) {
        auto* exportsObject = JSC::constructEmptyObject(globalObject);
        RETURN_IF_EXCEPTION(scope, void());
        object = Bun::JSCommonJSModule::create(globalObject, keyStr, exportsObject, false, jsUndefined());
        strongExportsObject = { vm, exportsObject };
    } else {
        JSValue exportsObject = object->get(globalObject, WebCore::builtinNames(vm).exportsPublicName());
        RETURN_IF_EXCEPTION(scope, void());
        JSObject* exports = exportsObject.toObject(globalObject);
        RETURN_IF_EXCEPTION(scope, void());
        ASSERT(exports);
        strongExportsObject = { vm, exports };
    }

    JSC::Strong<JSC::JSObject> strongObject = { vm, object };

    auto* isolate = globalObject->V8GlobalInternals()->isolate();
    HandleScope hs(isolate);

    Local<Object> exports = hs.createLocal<Object>(vm, *strongExportsObject);
    Local<Value> module = hs.createLocal<Value>(vm, object);
    Local<Context> context = isolate->GetCurrentContext();
    if (mod->nm_context_register_func) {
        mod->nm_context_register_func(exports, module, context, mod->nm_priv);
    } else if (mod->nm_register_func) {
        mod->nm_register_func(exports, module, mod->nm_priv);
    } else {
        JSC::throwException(globalObject, scope,
            JSC::createError(globalObject, WTF::makeString("The module '"_s, keyStr, "' has no declared entry point."_s)));
        return;
    }
    RETURN_IF_EXCEPTION(scope, void());
}

} // namespace node
