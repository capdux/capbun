#pragma once

#include "root.h"
#include "headers-handwritten.h"
#include <JavaScriptCore/JSGlobalObject.h>
#include <JavaScriptCore/Strong.h>
#include <JavaScriptCore/WriteBarrier.h>
#include <wtf/HashSet.h>
#include "helpers.h"

BUN_DECLARE_HOST_FUNCTION(jsFunctionBunPlugin);
BUN_DECLARE_HOST_FUNCTION(jsFunctionBunPluginClear);

namespace Zig {

using namespace JSC;

class BunPlugin {
public:
    using VirtualModuleMap = WTF::HashMap<String, JSC::Strong<JSC::JSObject>>;

    // This is a list of pairs of regexps and functions to match against
    class Group {

    public:
        // JavaScriptCore/RegularExpression does exist however it does not JIT
        // We want JIT!
        // TODO: evaluate if using JSInternalFieldImpl(2) is faster
        Vector<JSC::Strong<JSC::RegExp>> filters = {};
        Vector<JSC::Strong<JSC::JSObject>> callbacks = {};
        BunPluginTarget target { BunPluginTargetBun };

        void append(JSC::VM& vm, JSC::RegExp* filter, JSC::JSObject* func);
        JSObject* find(JSC::JSGlobalObject* globalObj, String& path);
        void clear()
        {
            filters.clear();
            callbacks.clear();
        }
    };

    class Base {
    public:
        Group fileNamespace = {};
        Vector<String> namespaces = {};
        Vector<Group> groups = {};

        Group* group(const String& namespaceStr)
        {
            if (namespaceStr.isEmpty()) {
                return &fileNamespace;
            }

            for (size_t i = 0; i < namespaces.size(); i++) {
                if (namespaces[i] == namespaceStr) {
                    return &groups[i];
                }
            }

            return nullptr;
        }

        void append(JSC::VM& vm, JSC::RegExp* filter, JSC::JSObject* func, String& namespaceString);

        bool isEmpty() const { return fileNamespace.filters.isEmpty() && groups.isEmpty(); }

        void clear()
        {
            fileNamespace.clear();
            namespaces.clear();
            groups.clear();
        }
    };

    class OnLoad final : public Base {

    public:
        OnLoad()
            : Base()
        {
        }

        VirtualModuleMap* _Nullable virtualModules = nullptr;
        bool mustDoExpensiveRelativeLookup = false;
        // Starts at 1 so that a missing testFileOfModule entry (0) means a preload fetched the module.
        unsigned testFile = 1;
        WTF::HashMap<String, unsigned> testFileOfModule = {};
        WTF::HashMap<String, String> requirersOfCompiledFiles = {};
        WTF::HashMap<String, WTF::HashSet<String>> laterRequirersOfFilesFromSource = {};
        struct AnswerForImport {
            JSC::WriteBarrier<JSC::Unknown> answer;
            size_t next { 0 };
            size_t askedByRequire { 0 };
            bool hasRun { false };
            unsigned timesCleared { 0 };
        };
        using AnswersForImports = WTF::HashMap<String, AnswerForImport>;
        AnswersForImports answersForImports = {};
        struct KeyOfFileURL {
            unsigned pathLength { 0 };
            bool hasRun { false };
        };
        using KeysOfFileURLs = WTF::HashMap<String, KeyOfFileURL>;
        KeysOfFileURLs keysOfFileURLs = {};
        WTF::Vector<std::pair<uint32_t, JSC::Strong<JSC::JSObject>>> pendingCompiledMocks = {};
        struct CompiledMockFactory {
            uint32_t module;
            bool isWaitedFor;
            JSC::Strong<JSC::JSObject> mock;
            JSC::Strong<JSC::JSPromise> patched;
            bool isAwaitedByOwnFetch { false };
            bool wasStartedByRequire { false };
            bool isAwaitedByDetachedLoad { false };
            bool joinedFetchInFlight { false };
            bool joinedFetchWhenCalled { false };
            unsigned rejectedRequireCount { 0 };
            bool isInCurrentWalk { false };
            bool isAwaitedByImporter { false };
            uint64_t call { 0 };
            WTF::Vector<uint32_t, 1> modulesRequestedByWaiters;
            WTF::Vector<JSC::Strong<JSC::JSObject>, 1> waitingFactories;
        };
        WTF::Vector<CompiledMockFactory> compiledMockFactories = {};
        struct PatchOfRequiredMock {
            uint32_t module;
            JSC::Strong<JSC::JSObject> mock;
            JSC::Strong<JSC::JSPromise> patched;
        };
        WTF::Vector<PatchOfRequiredMock> patchesOfRequiredMocks = {};
        WTF::Vector<std::pair<String, JSC::Strong<JSC::JSObject>>> waitingMockFetches = {};
        WTF::Vector<String, 1> fetchesBlockedOnFactories = {};
        struct CompiledImporterLinkedBeforeMock {
            WTF::String mocked;
            WTF::String importer;
        };
        WTF::Vector<CompiledImporterLinkedBeforeMock> compiledImportersLinkedBeforeMocks = {};
        WTF::HashMap<String, unsigned> dataFilesResetUnderMocks = {};
        struct PendingModuleMock {
            JSC::Strong<JSC::JSObject> promise;
            JSC::Strong<JSC::JSObject> mock;
            WTF::String specifier;
        };
        Vector<PendingModuleMock> pendingModuleMocks = {};
        JSC::EncodedJSValue run(JSC::JSGlobalObject* globalObject, BunString* namespaceString, BunString* path);

        bool hasVirtualModules() const { return virtualModules != nullptr; }

        void addModuleMock(JSC::VM& vm, const String& path, JSC::JSObject* mock);

        std::optional<String> resolveVirtualModule(const String& path, const String& from);

        void clear()
        {
            Base::clear();
            delete virtualModules;
            virtualModules = nullptr;
            mustDoExpensiveRelativeLookup = false;
            pendingModuleMocks.clear();
        }

        ~OnLoad()
        {
            if (virtualModules) {
                delete virtualModules;
            }
        }
    };

    class OnResolve final : public Base {

    public:
        OnResolve()
            : Base()
        {
        }

        JSC::EncodedJSValue run(JSC::JSGlobalObject* globalObject, BunString* namespaceString, BunString* path, BunString* importer);

        bool isResolvingImportStatement = false;
    };
};

class GlobalObject;

} // namespace Zig

namespace Bun {
JSC::JSValue runVirtualModule(Zig::GlobalObject*, BunString* specifier, bool& wasModuleMock);
JSC::Structure* createModuleMockStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject, JSC::JSValue prototype);
}
