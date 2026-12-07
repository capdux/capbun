#include "ProcessBindingHTTPParser.h"
#include "ZigGlobalObject.h"
#include "llhttp/llhttp.h"

namespace Bun {

using namespace JSC;

void initProcessBindingHTTPParserProperties(JSGlobalObject* globalObject, ProcessBindingHTTPParser* binding)
{
    VM& vm = JSC::getVM(globalObject);
    auto methodsId = Identifier::fromString(vm, "methods"_s);
    if (binding->getDirect(vm, methodsId))
        return;

    auto throwScope = DECLARE_THROW_SCOPE(vm);

    JSArray* methods = constructEmptyArray(globalObject, nullptr, 35);
    RETURN_IF_EXCEPTION(throwScope, );

    int index = 0;
#define FOR_EACH_METHOD(num, name, string) \
    methods->putDirectIndex(globalObject, index++, jsString(vm, #string##_str)); \
    RETURN_IF_EXCEPTION(throwScope, );
    HTTP_METHOD_MAP(FOR_EACH_METHOD)
#undef FOR_EACH_METHOD

    JSArray* allMethods = constructEmptyArray(globalObject, nullptr, 47);
    RETURN_IF_EXCEPTION(throwScope, );

    int allIndex = 0;
#define FOR_EACH_METHOD(num, name, string) \
    allMethods->putDirectIndex(globalObject, allIndex++, jsString(vm, #string##_str)); \
    RETURN_IF_EXCEPTION(throwScope, );
    HTTP_ALL_METHOD_MAP(FOR_EACH_METHOD)
#undef FOR_EACH_METHOD

    constexpr unsigned attributes = PropertyAttribute::ReadOnly | PropertyAttribute::DontDelete;
    binding->putDirect(vm, methodsId, methods, attributes);
    binding->putDirect(vm, Identifier::fromString(vm, "allMethods"_s), allMethods, attributes);

    throwScope.release();
}

static JSValue ProcessBindingHTTPParser_HTTPParser(VM& vm, JSObject* binding)
{
    auto* lexicalGlobalObject = binding->globalObject();
    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);
    return globalObject->m_JSHTTPParserClassStructure.constructor(lexicalGlobalObject);
}

static JSValue ProcessBindingHTTPParser_ConnectionsList(VM& vm, JSObject* binding)
{
    auto* lexicalGlobalObject = binding->globalObject();
    auto* globalObject = defaultGlobalObject(lexicalGlobalObject);
    return globalObject->m_JSConnectionsListClassStructure.constructor(lexicalGlobalObject);
}

/* Source for ProcessBindingHTTPParser.lut.h
@begin processBindingHTTPParserTable
    HTTPParser                  ProcessBindingHTTPParser_HTTPParser         PropertyCallback
    ConnectionsList             ProcessBindingHTTPParser_ConnectionsList    PropertyCallback
@end
*/

#include "ProcessBindingHTTPParser.lut.h"

const ClassInfo ProcessBindingHTTPParser::s_info = { "ProcessBindingHTTPParser"_s, &Base::s_info, &processBindingHTTPParserTable, nullptr, CREATE_METHOD_TABLE(ProcessBindingHTTPParser) };

ProcessBindingHTTPParser* ProcessBindingHTTPParser::create(VM& vm, Structure* structure)
{
    ProcessBindingHTTPParser* binding = new (NotNull, allocateCell<ProcessBindingHTTPParser>(vm)) ProcessBindingHTTPParser(vm, structure);
    binding->finishCreation(vm);
    return binding;
}

Structure* ProcessBindingHTTPParser::createStructure(VM& vm, JSGlobalObject* globalObject)
{
    return Structure::create(vm, globalObject, jsNull(), TypeInfo(ObjectType, StructureFlags), info());
}

void ProcessBindingHTTPParser::finishCreation(VM& vm)
{
    Base::finishCreation(vm);
    ASSERT(inherits(info()));
}

} // namespace Bun
