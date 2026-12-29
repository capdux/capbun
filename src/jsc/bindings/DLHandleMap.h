#pragma once

#include "root.h"
#include "v8/node.h"
#include "napi.h"
#include <JavaScriptCore/VM.h>
#include <wtf/HashMap.h>
#include <wtf/Lock.h>
#include <wtf/Vector.h>
#include <variant>
#include <mutex>
#include <optional>

#if OS(WINDOWS)
#include <windows.h>
#endif

namespace Bun {

struct V8ModuleRegistration {
    node::node_module* module;
    std::optional<JSC::VMIdentifier> owner;

    static bool bindsToVM(const node::node_module& mod)
    {
        return !mod.nm_context_register_func && mod.nm_register_func && mod.nm_version == REPORTED_NODEJS_ABI_VERSION;
    }
};

using DLModuleRegistration = std::variant<V8ModuleRegistration, napi_module*>;

class DLHandleMap {
public:
#if OS(WINDOWS)
    using DLHandle = HMODULE;
#else
    using DLHandle = void*;
#endif

    static DLHandleMap& singleton()
    {
        static std::once_flag s_onceFlag;
        static DLHandleMap* s_instance = nullptr;
        std::call_once(s_onceFlag, [] {
            s_instance = new DLHandleMap();
        });
        return *s_instance;
    }

    void add(DLHandle handle, node::node_module* module, JSC::VM& vm)
    {
        ASSERT(handle != nullptr);
        ASSERT(module != nullptr);

        std::optional<JSC::VMIdentifier> owner;
        if (V8ModuleRegistration::bindsToVM(*module))
            owner = vm.identifier();

        WTF::Locker locker { m_lock };
        auto& registrations = m_map.ensure(handle, [] { return WTF::Vector<DLModuleRegistration>(); }).iterator->value;
        registrations.append(DLModuleRegistration(V8ModuleRegistration { module, owner }));
    }

    void add(DLHandle handle, napi_module* module)
    {
        ASSERT(handle != nullptr);
        ASSERT(module != nullptr);

        WTF::Locker locker { m_lock };
        auto& registrations = m_map.ensure(handle, [] { return WTF::Vector<DLModuleRegistration>(); }).iterator->value;
        registrations.append(DLModuleRegistration(module));
    }

    std::optional<WTF::Vector<DLModuleRegistration>> get(DLHandle handle)
    {
        ASSERT(handle != nullptr);

        WTF::Locker locker { m_lock };
        auto it = m_map.find(handle);
        if (it == m_map.end())
            return std::nullopt;
        return it->value;
    }

    bool claimForVM(DLHandle handle, JSC::VM& vm)
    {
        ASSERT(handle != nullptr);
        auto identifier = vm.identifier();

        WTF::Locker locker { m_lock };
        auto it = m_map.find(handle);
        if (it == m_map.end())
            return true;

        auto& registrations = it->value;
        for (auto& registration : registrations) {
            auto* v8Module = std::get_if<V8ModuleRegistration>(&registration);
            if (v8Module && v8Module->owner && *v8Module->owner != identifier)
                return false;
        }

        for (auto& registration : registrations) {
            auto* v8Module = std::get_if<V8ModuleRegistration>(&registration);
            if (v8Module && V8ModuleRegistration::bindsToVM(*v8Module->module))
                v8Module->owner = identifier;
        }

        return true;
    }

    void vmDestroyed(JSC::VMIdentifier identifier)
    {
        WTF::Locker locker { m_lock };
        for (auto& registrations : m_map.values()) {
            for (auto& registration : registrations) {
                auto* v8Module = std::get_if<V8ModuleRegistration>(&registration);
                if (v8Module && v8Module->owner == identifier)
                    v8Module->owner.reset();
            }
        }
    }

private:
    DLHandleMap() = default;
    ~DLHandleMap() = default;

    DLHandleMap(const DLHandleMap&) = delete;
    DLHandleMap& operator=(const DLHandleMap&) = delete;

    WTF::Lock m_lock;
    WTF::HashMap<DLHandle, WTF::Vector<DLModuleRegistration>> m_map;
};

} // namespace Bun
