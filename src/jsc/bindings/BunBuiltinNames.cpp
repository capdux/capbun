#include "root.h"
#include "BunBuiltinNames.h"
#if ENABLE(AOT)
#include "BunAOTCompile.h"
#include <JavaScriptCore/AOTHost.h>
#endif

namespace WebCore {

#if ENABLE(AOT)
static constexpr ASCIILiteral builtinNameStrings[] = {
#define BUN_BUILTIN_NAME_STRING(name) #name ""_s,
    BUN_COMMON_PRIVATE_IDENTIFIERS_EACH_PROPERTY_NAME(BUN_BUILTIN_NAME_STRING)
#undef BUN_BUILTIN_NAME_STRING
};
#endif

// FIXME: Remove the __attribute__((nodebug)) when <rdar://68246686> is fixed.
// optnone: with the ctor as the only function in this TU, ModuleInlinerWrapperPass
// otherwise spends ~90s repeatedly devirtualizing/inlining the ~400 Identifier
// calls. The ctor runs once at VM init.
#if COMPILER(CLANG)
__attribute__((nodebug, optnone))
#endif
BunBuiltinNames::BunBuiltinNames(JSC::VM& vm)
    : m_vm(vm)
          BUN_COMMON_PRIVATE_IDENTIFIERS_EACH_PROPERTY_NAME(INITIALIZE_BUILTIN_NAMES)
{
#define EXPORT_NAME(name) m_vm.propertyNames->appendExternalName(name##PublicName(), name##PrivateName());
    BUN_COMMON_PRIVATE_IDENTIFIERS_EACH_PROPERTY_NAME(EXPORT_NAME)
#undef EXPORT_NAME
}

BunBuiltinNames::~BunBuiltinNames() = default;

} // namespace WebCore

#if ENABLE(AOT)
extern "C" void Bun__AOT__setNamesOfHost()
{
    static constexpr uint32_t fingerprint = JSC::AOT::fingerprintOfNames(WebCore::builtinNameStrings);
    JSC::AOT::setNamesOfHost(WebCore::builtinNameStrings, fingerprint);
}
#endif
