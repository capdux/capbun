/*
 * Copyright (C) 2017-2023 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "AbortSignal.h"

#include "AbortAlgorithm.h"
#include "DOMException.h"
// #include "DOMTimer.h"
#include "Event.h"
#include "EventNames.h"
#include "JSDOMException.h"
#include "JavaScriptCore/JSCJSValue.h"
#include "ScriptExecutionContext.h"
#include "WebCoreOpaqueRoot.h"
#include "wtf/DebugHeap.h"
#include <wtf/TZoneMallocInlines.h>
#include <JavaScriptCore/Exception.h>
#include <JavaScriptCore/JSCast.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(AbortSignal);

extern "C" AbortSignalTimeout AbortSignal__Timeout__create(void* vm, AbortSignal* signal, uint64_t milliseconds);
extern "C" void AbortSignal__Timeout__run(AbortSignalTimeout timeout, void* vm);
extern "C" void AbortSignal__Timeout__deinit(AbortSignalTimeout timeout);

Ref<AbortSignal> AbortSignal::create(ScriptExecutionContext* context)
{
    return adoptRef(*new AbortSignal(context));
}

// https://dom.spec.whatwg.org/#dom-abortsignal-abort
Ref<AbortSignal> AbortSignal::abort(JSDOMGlobalObject& globalObject, ScriptExecutionContext& context, JSC::JSValue reason)
{
    UNUSED_PARAM(globalObject);
    ASSERT(reason);
    auto signal = adoptRef(*new AbortSignal(&context, Aborted::Yes, reason));
    if (reason.isUndefined())
        signal->m_commonReason = CommonAbortReason::UserAbort;
    return signal;
}

// https://dom.spec.whatwg.org/#dom-abortsignal-timeout
Ref<AbortSignal> AbortSignal::timeout(ScriptExecutionContext& context, uint64_t milliseconds)
{
    auto signal = adoptRef(*new AbortSignal(&context));
    signal->m_timeout = AbortSignal__Timeout__create(bunVM(context.vm()), signal.ptr(), milliseconds);
    ASSERT(signal->m_timeout);
    signal->ref();
    return signal;
}

Ref<AbortSignal> AbortSignal::any(ScriptExecutionContext& context, const Vector<RefPtr<AbortSignal>>& signals)
{
    Ref resultSignal = AbortSignal::create(&context);

    auto abortedSignalIndex = signals.findIf([](auto& signal) { return signal->aborted(); });
    if (abortedSignalIndex != notFound) {
        resultSignal->signalAbort(signals[abortedSignalIndex]->jsReason(*context.jsGlobalObject()));
        return resultSignal;
    }

    resultSignal->markAsDependent();
    for (auto& signal : signals)
        resultSignal->addSourceSignal(*signal);

    return resultSignal;
}

AbortSignal::AbortSignal(ScriptExecutionContext* context, Aborted aborted, JSC::JSValue reason)
    : ContextDestructionObserver(context)
    , m_reason(reason)
    , m_flags(aborted == Aborted::Yes ? static_cast<uint8_t>(AbortSignalFlags::Aborted) : 0)
{
    ASSERT(reason);
}

AbortSignal::~AbortSignal()
{
    // Invalidate WeakPtrs to this signal before our members (notably
    // m_algorithms) are destroyed. A listener registered on this signal
    // with { signal: this } stores a WeakPtr<AbortSignal> back to us on its
    // RegisteredEventListener; without this the base ~EventTarget() (which
    // runs after m_algorithms is freed but before the CanMakeWeakPtr base
    // destructor revokes the factory) would call markAsRemoved(), resolve
    // that WeakPtr, ref() a mid-deletion object, and call removeAlgorithm()
    // on the freed vector. Clearing only the impl's object pointer leaves
    // the impl itself (and the EventTargetData it hosts) intact so
    // ~EventTarget()'s eventTargetData() lookup still works.
    if (auto* impl = weakPtrFactory().impl())
        impl->clear();

    cancelTimer();
}

JSValue AbortSignal::jsReason(JSC::JSGlobalObject& globalObject)
{
    JSValue existingValue = m_reason.getValue(jsUndefined());
    if (existingValue.isUndefined()) {
        if (m_commonReason != CommonAbortReason::None) {
            existingValue = toJS(&globalObject, m_commonReason);
            m_commonReason = CommonAbortReason::None;
            m_reason.set(globalObject.vm(), wrapper(), existingValue);
        }
    }

    return existingValue;
}

void AbortSignal::addSourceSignal(AbortSignal& signal)
{
    if (signal.isDependent()) {
        for (Ref sourceSignal : signal.sourceSignals())
            addSourceSignal(sourceSignal);
        return;
    }
    ASSERT(!signal.aborted());
    ASSERT(signal.sourceSignals().computeIsEmpty());
    m_sourceSignals.add(signal);
    signal.addDependentSignal(*this);
}

void AbortSignal::addDependentSignal(AbortSignal& signal)
{
    m_dependentSignals.add(signal);
}

void AbortSignal::cancelTimer()
{
    if (auto timeout = std::exchange(m_timeout, nullptr)) {
        AbortSignal__Timeout__deinit(timeout);
    }
}

void AbortSignal::markAborted(JSC::JSValue reason)
{
    applyFlags(static_cast<uint8_t>(AbortSignalFlags::Aborted) | static_cast<uint8_t>(AbortSignalFlags::IsFiringEventListeners));
    if (isDependent()) {
        for (Ref sourceSignal : std::exchange(m_sourceSignals, {})) {
            sourceSignal->m_dependentSignals.remove(*this);
            if (!sourceSignal->wrapper())
                sourceSignal->releaseTimeoutIfUnobserved();
        }
    } else {
        m_sourceSignals.clear();
    }

    ASSERT(reason);
    if (auto* context = scriptExecutionContext())
        m_reason.set(context->vm(), wrapper(), reason);
    else
        m_reason.setWeakly(reason);

    cancelTimer();
}

static bool isTerminatingScript(ScriptExecutionContext* context)
{
    if (!context || !context->jsGlobalObject())
        return false;
    auto& vm = context->vm();
    return vm.hasPendingTerminationException() || (vm.hasTerminationRequest() && !vm.traps().isDeferringTermination());
}

void AbortSignal::runAbortSteps()
{
    auto* context = scriptExecutionContext();
    auto reason = context && context->jsGlobalObject() ? jsReason(*context->jsGlobalObject()) : m_reason.getValue();
    ASSERT(reason);

    auto callbacks = std::exchange(m_native_callbacks, {});
    for (auto callback : callbacks) {
        const auto [ctx, func] = callback;
        func(ctx, JSC::JSValue::encode(reason));
    }

    // 1. For each algorithm of signal's abort algorithms: run algorithm.
    //    2. Empty signal's abort algorithms. (std::exchange empties)
    auto algorithms = std::exchange(m_algorithms, {});
    for (size_t i = 0; i < algorithms.size(); ++i) {
        if (isTerminatingScript(context)) {
            Vector<std::pair<uint32_t, Algorithm>> remainingAlgs;
            for (size_t j = i; j < algorithms.size(); ++j)
                remainingAlgs.append(WTF::move(algorithms[j]));
            Vector<std::pair<uint32_t, Ref<AbortAlgorithm>>> abortAlgorithms;
            {
                Locker locker { m_abortAlgorithmsLock };
                abortAlgorithms = std::exchange(m_abortAlgorithms, {});
            }
            EventListenerVector snapshottedListeners = eventListeners(eventNames().abortEvent);
            context->postTask([self = Ref<AbortSignal>(*this), reasonVal = JSC::Strong<JSC::Unknown>(context->vm(), reason), algs = WTF::move(remainingAlgs), abortAlgs = WTF::move(abortAlgorithms), listeners = WTF::move(snapshottedListeners)](ScriptExecutionContext&) mutable {
                auto r = reasonVal.get();
                for (auto& alg : algs)
                    alg.second(r);
                for (auto& pair : abortAlgs)
                    pair.second->handleEvent(r);
                if (!listeners.isEmpty())
                    self->innerInvokeEventListeners(Event::create(eventNames().abortEvent, Event::CanBubble::No, Event::IsCancelable::No).get(), WTF::move(listeners), EventInvokePhase::Bubbling);
                self->setIsFiringEventListeners(false);
            });
            return;
        }
        algorithms[i].second(reason);
    }

    Vector<std::pair<uint32_t, Ref<AbortAlgorithm>>> abortAlgorithms;
    {
        Locker locker { m_abortAlgorithmsLock };
        abortAlgorithms = std::exchange(m_abortAlgorithms, {});
    }
    for (size_t i = 0; i < abortAlgorithms.size(); ++i) {
        if (isTerminatingScript(context)) {
            Vector<std::pair<uint32_t, Ref<AbortAlgorithm>>> remainingAbortAlgs;
            for (size_t j = i; j < abortAlgorithms.size(); ++j)
                remainingAbortAlgs.append(WTF::move(abortAlgorithms[j]));
            EventListenerVector snapshottedListeners = eventListeners(eventNames().abortEvent);
            context->postTask([self = Ref<AbortSignal>(*this), reasonVal = JSC::Strong<JSC::Unknown>(context->vm(), reason), abortAlgs = WTF::move(remainingAbortAlgs), listeners = WTF::move(snapshottedListeners)](ScriptExecutionContext&) mutable {
                auto r = reasonVal.get();
                for (auto& pair : abortAlgs)
                    pair.second->handleEvent(r);
                if (!listeners.isEmpty())
                    self->innerInvokeEventListeners(Event::create(eventNames().abortEvent, Event::CanBubble::No, Event::IsCancelable::No).get(), WTF::move(listeners), EventInvokePhase::Bubbling);
                self->setIsFiringEventListeners(false);
            });
            return;
        }
        abortAlgorithms[i].second->handleEvent(reason);
    }

    // 3. Fire an event named abort at signal.
    if (hasEventListeners(eventNames().abortEvent))
        dispatchEvent(Event::create(eventNames().abortEvent, Event::CanBubble::No, Event::IsCancelable::No));
    setIsFiringEventListeners(false);
}

// https://dom.spec.whatwg.org/#abortsignal-signal-abort
void AbortSignal::signalAbort(JSC::JSValue reason)
{
    // 1. If signal’s aborted flag is set, then return.
    if (aborted())
        return;

    // signalAbort() is the sole path for releasing the extra ref that
    // timeout() took — for ALL abort paths, including when the timer fires
    // naturally (dispatch -> signal -> signalAbort -> deref).
    // Timeout::dispatch() intentionally does NOT call unref().
    // Defer the deref until after all abort work is done so `this` stays
    // alive throughout.
    bool hadTimeout = m_timeout != nullptr;

    // 2. Set signal’s abort reason to reason if it is given; otherwise to a new "AbortError" DOMException.
    markAborted(reason);

    Vector<Ref<AbortSignal>> dependentSignalsToAbort;

    for (Ref dependentSignal : std::exchange(m_dependentSignals, {})) {
        if (!dependentSignal->aborted()) {
            dependentSignal->markAborted(reason);
            dependentSignalsToAbort.append(WTF::move(dependentSignal));
        }
    }

    // 5. Run the abort steps
    runAbortSteps();

    // 6. For each dependentSignal of dependentSignalsToAbort, run the abort steps for dependentSignal.
    auto* context = scriptExecutionContext();
    for (size_t i = 0; i < dependentSignalsToAbort.size(); ++i) {
        if (isTerminatingScript(context)) {
            Vector<std::pair<Ref<AbortSignal>, EventListenerVector>> remaining;
            for (size_t j = i; j < dependentSignalsToAbort.size(); ++j) {
                auto& dep = dependentSignalsToAbort[j];
                auto* depCtx = dep->scriptExecutionContext();
                if (depCtx && depCtx->jsGlobalObject()) {
                    auto& vm = depCtx->vm();
                    bool hadTerm = vm.hasPendingTerminationException() || vm.hasTerminationRequest();
                    if (hadTerm) {
                        auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
                        vm.clearHasTerminationRequest();
                        if (scope.exception() && vm.isTerminationException(scope.exception()))
                            scope.clearException();
                    }
                    auto depReason = dep->jsReason(*depCtx->jsGlobalObject());
                    for (auto callback : std::exchange(dep->m_native_callbacks, {})) {
                        const auto [ctxCb, func] = callback;
                        func(ctxCb, JSC::JSValue::encode(depReason));
                    }
                    if (hadTerm) {
                        vm.ensureTerminationException();
                        vm.setHasTerminationRequest();
                        vm.throwTerminationException();
                    }
                } else {
                    auto depReason = dep->m_reason.getValue();
                    for (auto callback : std::exchange(dep->m_native_callbacks, {})) {
                        const auto [ctxCb, func] = callback;
                        func(ctxCb, JSC::JSValue::encode(depReason));
                    }
                }
                EventListenerVector snap = dep->eventListeners(eventNames().abortEvent);
                remaining.append({ WTF::move(dep), WTF::move(snap) });
            }
            context->postTask([rest = WTF::move(remaining)](ScriptExecutionContext&) mutable {
                for (auto& entry : rest) {
                    auto& dep = entry.first;
                    auto* ctx = dep->scriptExecutionContext();
                    auto r = ctx && ctx->jsGlobalObject() ? dep->jsReason(*ctx->jsGlobalObject()) : dep->m_reason.getValue();
                    for (auto callback : std::exchange(dep->m_native_callbacks, {})) {
                        const auto [ctxCb, func] = callback;
                        func(ctxCb, JSC::JSValue::encode(r));
                    }
                    for (auto& alg : std::exchange(dep->m_algorithms, {}))
                        alg.second(r);
                    Vector<std::pair<uint32_t, Ref<AbortAlgorithm>>> abortAlgs;
                    {
                        Locker locker { dep->m_abortAlgorithmsLock };
                        abortAlgs = std::exchange(dep->m_abortAlgorithms, {});
                    }
                    for (auto& pair : abortAlgs)
                        pair.second->handleEvent(r);
                    if (!entry.second.isEmpty())
                        dep->innerInvokeEventListeners(Event::create(eventNames().abortEvent, Event::CanBubble::No, Event::IsCancelable::No).get(), WTF::move(entry.second), EventInvokePhase::Bubbling);
                    dep->setIsFiringEventListeners(false);
                }
            });
            break;
        }
        dependentSignalsToAbort[i]->runAbortSteps();
    }

    // Release the extra ref from timeout() now that all abort work is done.
    if (hadTimeout)
        deref();
}

void AbortSignal::signalAbort(JSC::JSGlobalObject* globalObject, CommonAbortReason reason)
{
    // 1. If signal's aborted flag is set, then return.
    if (aborted())
        return;

    m_commonReason = reason;
    signalAbort(toJS(globalObject, reason));
}

void AbortSignal::cleanNativeBindings(void* ref)
{
    auto callbacks = std::exchange(m_native_callbacks, {});

    callbacks.removeAllMatching([=](auto callback) {
        const auto [ctx, func] = callback;
        return ctx == ref;
    });

    std::exchange(m_native_callbacks, WTF::move(callbacks));
    this->eventListenersDidChange();
}

// https://dom.spec.whatwg.org/#abortsignal-follow
void AbortSignal::signalFollow(AbortSignal& signal)
{
    if (aborted())
        return;

    if (signal.aborted()) {
        signalAbort(signal.jsReason(*scriptExecutionContext()->jsGlobalObject()));
        return;
    }

    ASSERT(!m_followingSignal);
    m_followingSignal = signal;
    signal.addAlgorithm([weakThis = WeakPtr { *this }](JSC::JSValue reason) {
        if (RefPtr signal = weakThis.get())
            signal->signalAbort(reason);
    });
}

void AbortSignal::releaseTimeoutIfUnobserved()
{
    if (wrapper())
        return;
    if (refCount() > 2)
        return;
    if (!m_timeout || aborted() || hasAbortEventListener())
        return;
    if (!m_native_callbacks.isEmpty() || !m_algorithms.isEmpty() || hasPendingActivity())
        return;
    if (!m_dependentSignals.computeIsEmpty())
        return;

    bool shouldDeref = false;
    {
        Locker locker { m_abortAlgorithmsLock };
        if (m_abortAlgorithms.isEmpty()) {
            cancelTimer();
            shouldDeref = true;
        }
    }
    // Release the extra ref after the lock is released, since deref()
    // may destroy `this` (and m_abortAlgorithmsLock with it).
    if (shouldDeref)
        deref(); // balances the ref() in AbortSignal::timeout()
}

void AbortSignal::eventListenersDidChange()
{
    bool hasListeners = hasEventListeners(eventNames().abortEvent) or !m_native_callbacks.isEmpty();
    setHasAbortEventListener(hasListeners);
}

uint32_t AbortSignal::addAbortAlgorithmToSignal(AbortSignal& signal, Ref<AbortAlgorithm>&& algorithm)
{
    if (signal.aborted()) {
        // TODO: Null check.
        algorithm->handleEvent(signal.jsReason(*signal.scriptExecutionContext()->jsGlobalObject()));
        return 0;
    }
    auto identifier = ++signal.m_algorithmIdentifier;
    Locker locker { signal.m_abortAlgorithmsLock };
    signal.m_abortAlgorithms.append(std::make_pair(identifier, WTF::move(algorithm)));
    return identifier;
}

void AbortSignal::removeAbortAlgorithmFromSignal(AbortSignal& signal, uint32_t algorithmIdentifier)
{
    Locker locker { signal.m_abortAlgorithmsLock };
    signal.m_abortAlgorithms.removeFirstMatching([algorithmIdentifier](auto& pair) {
        return pair.first == algorithmIdentifier;
    });
}

uint32_t AbortSignal::addAlgorithm(Algorithm&& algorithm)
{
    m_algorithms.append(std::make_pair(++m_algorithmIdentifier, WTF::move(algorithm)));
    return m_algorithmIdentifier;
}

void AbortSignal::removeAlgorithm(uint32_t algorithmIdentifier)
{
    m_algorithms.removeFirstMatching([algorithmIdentifier](auto& pair) {
        return pair.first == algorithmIdentifier;
    });
}

void AbortSignal::throwIfAborted(JSC::JSGlobalObject& lexicalGlobalObject)
{
    if (!aborted())
        return;

    Ref vm = lexicalGlobalObject.vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue reason = jsReason(lexicalGlobalObject);
    RETURN_IF_EXCEPTION(scope, );
    throwException(&lexicalGlobalObject, scope, reason);
}

WebCoreOpaqueRoot root(AbortSignal* signal)
{
    return WebCoreOpaqueRoot { signal };
}

size_t AbortSignal::memoryCost() const
{
    return sizeof(AbortSignal) + m_native_callbacks.sizeInBytes() + m_algorithms.sizeInBytes() + m_abortAlgorithms.sizeInBytes() + m_sourceSignals.capacity() + m_dependentSignals.capacity();
}

template<typename Visitor>
void AbortSignal::visitAbortAlgorithms(Visitor& visitor)
{
    Locker locker { m_abortAlgorithmsLock };
    for (auto& pair : m_abortAlgorithms)
        pair.second->visitJSFunction(visitor);
}

template void AbortSignal::visitAbortAlgorithms(JSC::AbstractSlotVisitor&);
template void AbortSignal::visitAbortAlgorithms(JSC::SlotVisitor&);

} // namespace WebCore
