
#include "root.h"
#include "ZigGlobalObject.h"
#include "BunGlobalScope.h"
#include "JavaScriptCore/VM.h"
#include "JavaScriptCore/VMTraps.h"
#include "JavaScriptCore/VMTrapsInlines.h"
#include "JavaScriptCore/LazyClassStructure.h"
#include "JavaScriptCore/LazyClassStructureInlines.h"
#include "JavaScriptCore/JSGlobalProxy.h"
#include "BunClientData.h"

namespace Bun {

using namespace JSC;

void GlobalScope::finishCreation(JSC::VM& vm)
{
    Base::finishCreation(vm);
    ASSERT(inherits(info()));

    m_encodeIntoObjectStructure.initLater(
        [](const JSC::LazyProperty<JSC::JSGlobalObject, JSC::Structure>::Initializer& init) {
            auto& vm = init.vm;
            auto& globalObject = *init.owner;
            Structure* structure = globalObject.structureCache().emptyObjectStructureForPrototype(&globalObject, globalObject.objectPrototype(), 2);
            PropertyOffset offset;
            auto clientData = WebCore::clientData(vm);
            structure = Structure::addPropertyTransition(vm, structure, clientData->builtinNames().readPublicName(), 0, offset);
            RELEASE_ASSERT(offset == 0);
            structure = Structure::addPropertyTransition(vm, structure, clientData->builtinNames().writtenPublicName(), 0, offset);
            RELEASE_ASSERT(offset == 1);
            init.set(structure);
        });
}

DEFINE_VISIT_CHILDREN(GlobalScope);

template<typename Visitor>
void GlobalScope::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    GlobalScope* thisObject = uncheckedDowncast<GlobalScope>(cell);
    ASSERT_GC_OBJECT_INHERITS(thisObject, info());
    Base::visitChildren(thisObject, visitor);

    thisObject->m_encodeIntoObjectStructure.visit(visitor);
}

bool GlobalScope::setPrototype(JSObject* object, JSGlobalObject* globalObject, JSValue prototype, bool shouldThrowIfCantSet)
{
    VM& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto* thisObject = uncheckedDowncast<GlobalScope>(object);
    JSObject* globalProxy = thisObject->globalThis();

    if (prototype.isObject()) {
        JSValue cursor = prototype;
        while (cursor.isObject()) {
            JSObject* protoObj = asObject(cursor);
            if (protoObj == thisObject || (globalProxy && protoObj == globalProxy)) {
                if (shouldThrowIfCantSet)
                    throwTypeError(globalObject, scope, "cyclic __proto__ value"_s);
                return false;
            }
            if (auto* proxy = dynamicDowncast<JSGlobalProxy>(protoObj); proxy && proxy->target() == thisObject) {
                if (shouldThrowIfCantSet)
                    throwTypeError(globalObject, scope, "cyclic __proto__ value"_s);
                return false;
            }
            cursor = protoObj->getPrototype(globalObject);
            RETURN_IF_EXCEPTION(scope, false);
        }
    }

    RELEASE_AND_RETURN(scope, Base::setPrototype(object, globalObject, prototype, shouldThrowIfCantSet));
}

const JSC::ClassInfo GlobalScope::s_info = { "GlobalScope"_s, &Base::s_info, nullptr, nullptr, CREATE_METHOD_TABLE(GlobalScope) };

}
