#include "root.h"
#include "BunClientData.h"
#include "ZigGlobalObject.h"
#include "JSNextTickQueue.h"

#include <JavaScriptCore/VM.h>
#include <JavaScriptCore/Heap.h>
#include <JavaScriptCore/MicrotaskQueue.h>

extern "C" int Bun__defaultRemainingRunsUntilSkipReleaseAccess;
extern "C" size_t Bun__EventLoop__queuedTaskCount();
static thread_local int pendingIdleGCWaitSteps = 0;

extern "C" void Bun__noteIdleGCRequested()
{
    pendingIdleGCWaitSteps = 8;
}

// Returns whether a finalizer queued a task, in which case the wait must not block.
extern "C" bool Bun__JSC_onBeforeWait(JSC::VM* _Nonnull vm)
{
    ASSERT(vm);
    const size_t queuedTasks = Bun__EventLoop__queuedTaskCount();
    const bool previouslyHadAccess = vm->heap.hasAccess();
    // sanity check for debug builds to ensure we're not doing a
    // use-after-free here
    ASSERT(vm->refCount() > 0);
    if (previouslyHadAccess) {

        // Releasing heap access is a balance between:
        // 1. CPU usage
        // 2. Memory usage
        //
        // Not releasing heap access causes benchmarks like
        // https://github.com/oven-sh/bun/pull/14885 to regress due to
        // finalizers not being called quickly enough.
        //
        // Releasing heap access too often causes high idle CPU usage.
        //
        // For the following code:
        // ```
        // setTimeout(() => {}, 10 * 1000)
        // ```
        //
        // command time -v when with defaultRemainingRunsUntilSkipReleaseAccess = 0:
        //
        //   Involuntary context switches: 605
        //
        // command time -v when with defaultRemainingRunsUntilSkipReleaseAccess = 5:
        //
        //   Involuntary context switches: 350
        //
        // command time -v when with defaultRemainingRunsUntilSkipReleaseAccess = 10:
        //
        //   Involuntary context switches: 241
        //
        // Also comapre the #14885 benchmark with different values.
        //
        // The idea here is if you entered JS "recently", running any
        // finalizers that might've been waiting to be run is a good idea.
        // But if you haven't, like if the process is just waiting on I/O
        // then don't bother.
        const int defaultRemainingRunsUntilSkipReleaseAccess = Bun__defaultRemainingRunsUntilSkipReleaseAccess;

        static thread_local int remainingRunsUntilSkipReleaseAccess = 0;

        // Note: usage of `didEnterVM` in JSC::VM conflicts with Options::validateDFGClobberize
        // We don't need to use that option, so it should be fine.
        if (vm->didEnterVM) {
            vm->didEnterVM = false;
            remainingRunsUntilSkipReleaseAccess = defaultRemainingRunsUntilSkipReleaseAccess;
        }

        if (remainingRunsUntilSkipReleaseAccess-- > 0 || pendingIdleGCWaitSteps > 0) {
            if (pendingIdleGCWaitSteps > 0)
                pendingIdleGCWaitSteps--;
            // Constellation:
            // > If you are not moving a VM to the different thread, then you can aquire the access and do not need to release
            vm->heap.stopIfNecessary();
            vm->didEnterVM = false;
        }
    }
    return Bun__EventLoop__queuedTaskCount() > queuedTasks;
}

// Whether a checkpoint has something to run: a scheduled tick, a queued microtask, or a rejection that is still to be reported.
extern "C" bool Bun__hasJobsForCheckpoint(Zig::GlobalObject* globalObject)
{
    auto* nextTickQueue = globalObject->m_nextTickQueue.get();
    return (nextTickQueue && !nextTickQueue->isEmpty()) || !globalObject->vm().defaultMicrotaskQueue().isEmpty() || globalObject->hasRejectedPromisesToReport();
}
