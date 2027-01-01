/*
 * Copyright (C) 2008 Apple Inc. All Rights Reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include "config.h"
#include "MessagePort.h"

#include "BunClientData.h"
#include "EventNames.h"
#include "MessageEvent.h"
#include "MessagePortPipe.h"
#include "MessageWithMessagePorts.h"
#include "StructuredSerializeOptions.h"
#include "WebCoreOpaqueRoot.h"
#include <JavaScriptCore/ObjectConstructor.h>
#include <wtf/TZoneMallocInlines.h>

extern "C" void Bun__eventLoop__incrementRefConcurrently(void* bunVM, int delta);

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(MessagePort);

Ref<MessagePort> MessagePort::create(ScriptExecutionContext& context, Ref<MessagePortPipe>&& pipe, uint8_t side)
{
    return adoptRef(*new MessagePort(context, WTF::move(pipe), side));
}

MessagePort::MessagePort(ScriptExecutionContext& context, Ref<MessagePortPipe>&& pipe, uint8_t side)
    : ContextDestructionObserver(&context)
    , m_pipe(WTF::move(pipe))
    , m_side(side)
{
    // The WeakPtrFactory must be initialized on the owning thread.
    initializeWeakPtrFactory();
}

MessagePort::~MessagePort()
{
    if (!m_isDetached)
        m_pipe->close(m_side);
}

ExceptionOr<void> MessagePort::postMessage(JSC::JSGlobalObject& state, JSC::JSValue messageValue, StructuredSerializeOptions&& options)
{
    Vector<RefPtr<MessagePort>> ports;
    auto messageData = SerializedScriptValue::create(state, messageValue, WTF::move(options.transfer), ports, SerializationForStorage::No, SerializationContext::WorkerPostMessage);
    if (messageData.hasException())
        return messageData.releaseException();

    if (!isEntangled())
        return {};

    Vector<TransferredMessagePort> transferredPorts;
    if (!ports.isEmpty()) {
        // A port may not be posted through itself. Posting its own entangled
        // peer detaches the peer and loses the channel without throwing (Node compat).
        for (auto& port : ports) {
            if (port.get() == this)
                return Exception { DataCloneError };
        }
        auto disentangled = MessagePort::disentanglePorts(WTF::move(ports));
        if (disentangled.hasException())
            return disentangled.releaseException();
        transferredPorts = disentangled.releaseReturnValue();
    }

    m_pipe->send(m_side, MessageWithMessagePorts { messageData.releaseReturnValue(), WTF::move(transferredPorts) });
    return {};
}

void MessagePort::start()
{
    if (m_started || !isEntangled())
        return;
    m_started = true;

    auto* context = scriptExecutionContext();
    ASSERT(context);
    // From the pipe's point of view "attached" means "ready to have drains
    // scheduled on my behalf" — that is exactly what start() promises.
    m_pipe->attach(m_side, context->identifier(), ThreadSafeWeakPtr<MessagePort> { *this });
}

void MessagePort::close()
{
    closeInternal(false);
}

void MessagePort::closeInternal(bool force)
{
    if (m_isDetached)
        return;

    if (!force && m_dispatchDepth > 0 && scriptExecutionContext() && scriptExecutionContext()->globalObject()) {
        m_closePending = true;
        m_pipe->markClosed(m_side);
        return;
    }

    m_isDetached = true;
    m_closePending = false;

    bool shouldDispatchClose = m_hasCloseEventListener && !m_closeEventDispatched && scriptExecutionContext() && scriptExecutionContext()->globalObject();
    if (shouldDispatchClose)
        m_closeEventPending = true;

    // m_pipe is held for the port's whole lifetime (the GC thread reads
    // it in hasPendingActivity()); marking our side Closed is sufficient.
    m_pipe->close(m_side);

    if (!shouldDispatchClose)
        removeAllEventListeners();

    // Release the self-reference taken by jsRef() (set when .onmessage is
    // assigned or .ref() is called from JS). The JS .close() binding calls
    // jsUnref() first, so m_hasRef is already false on that path; we only
    // reach this branch when close() runs without a preceding jsUnref() —
    // most importantly from contextDestroyed() during Worker teardown.
    // Without this, the self-ref pins the MessagePort past the JS wrapper
    // sweep and it leaks forever.
    if (m_hasRef) {
        m_hasRef = false;
        if (auto* context = scriptExecutionContext())
            context->unrefEventLoop();
        deref();
    }

    if (shouldDispatchClose) {
        if (auto* context = scriptExecutionContext()) {
            context->postTask([weakThis = ThreadSafeWeakPtr { *this }](ScriptExecutionContext&) {
                if (RefPtr port = weakThis.get())
                    port->dispatchCloseEvent();
            });
        }
    }
}

void MessagePort::flushQueuedMessagesBeforeClose()
{
    if (!m_started || m_isDetached || m_closePending)
        return;

    auto* context = scriptExecutionContext();
    if (!context || !context->globalObject())
        return;

    auto* globalObject = defaultGlobalObject(context->globalObject());
    auto expectedCtx = context->identifier();

    while (!m_isDetached && !m_closePending && isListening()) {
        auto message = m_pipe->takeOneIfAttached(m_side, expectedCtx, this);
        if (!message)
            break;

        beginDispatch();
        dispatchOneMessage(*context, WTF::move(*message));
        endDispatch();

        if (globalObject->drainMicrotasks())
            break;
    }
}

void MessagePort::peerClosed()
{
    if (m_isDetached || m_closePending)
        return;

    flushQueuedMessagesBeforeClose();

    if (m_isDetached || m_closePending)
        return;

    if (!m_closeEventDispatched && m_hasCloseEventListener && scriptExecutionContext() && scriptExecutionContext()->globalObject()) {
        m_closeEventPending = true;
        dispatchCloseEvent();
    }

    if (m_hasRef) {
        m_hasRef = false;
        if (auto* context = scriptExecutionContext())
            context->unrefEventLoop();
        deref();
    }
}

void MessagePort::dispatchCloseEvent()
{
    if (!m_closeEventPending || m_closeEventDispatched)
        return;

    m_closeEventDispatched = true;
    m_closeEventPending = false;

    Ref protectedThis { *this };
    if (auto* context = scriptExecutionContext(); context && context->globalObject() && hasEventListeners(eventNames().closeEvent)) {
        auto event = Event::create(eventNames().closeEvent, Event::CanBubble::No, Event::IsCancelable::No);
        EventTarget::dispatchEvent(event);
    }

    m_hasCloseEventListener = false;
    if (m_isDetached) {
        removeAllEventListeners();
        m_hasMessageEventListener = false;
    }
}

void MessagePort::endDispatch()
{
    ASSERT(m_dispatchDepth > 0);
    if (--m_dispatchDepth == 0 && m_closePending)
        closeInternal(true);
}

TransferredMessagePort MessagePort::disentangle()
{
    ASSERT(isEntangled());

    // Drop any message listeners (and the event-loop ref they carry) while
    // this port is still attached to its context; after observeContext(null)
    // there would be nothing to unref.
    removeAllEventListeners();
    m_hasMessageEventListener = false;
    m_hasCloseEventListener = false;

    // Release the self-reference taken by jsRef() on the sending side. After
    // transfer this object is inert (the receiving side gets a fresh
    // MessagePort for the same pipe endpoint) and is no longer a destruction
    // observer, so nothing else will ever release a ref taken here.
    // The caller (disentanglePorts) holds a RefPtr, so deref() is safe.
    if (m_hasRef) {
        m_hasRef = false;
        if (auto* context = scriptExecutionContext())
            context->unrefEventLoop();
        deref();
    }

    // Hand the pipe endpoint to its next owner. Messages that arrive while
    // in transit buffer in the pipe; the receiving context's entangle()
    // re-attaches and flushes them. We keep our own ref to the pipe so the
    // GC thread can always dereference it — our side is detached, so all
    // further operations on it are no-ops.
    m_pipe->detach(m_side);
    m_isDetached = true;
    m_started = false;

    if (auto* context = scriptExecutionContext())
        context->willDestroyDestructionObserver(*this);
    observeContext(nullptr);

    return TransferredMessagePort { m_pipe.copyRef(), m_side };
}

Ref<MessagePort> MessagePort::entangle(ScriptExecutionContext& context, TransferredMessagePort&& transferred)
{
    ASSERT(transferred.pipe);
    auto port = MessagePort::create(context, transferred.pipe.releaseNonNull(), transferred.side);
    // Only transferred ports ref the event loop on message-listener
    // add/remove; ports that were never transferred (both ends of a local
    // MessageChannel) don't hold the process open.
    port->onDidChangeListener = &MessagePort::onDidChangeListenerImpl;
    return port;
}

void MessagePort::dispatchOneMessage(ScriptExecutionContext& context, MessageWithMessagePorts&& message)
{
    if (m_isDetached || !context.globalObject())
        return;

    auto* globalObject = defaultGlobalObject(context.globalObject());
    Ref vm = globalObject->vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    if (Zig::GlobalObject::scriptExecutionStatus(globalObject, globalObject) != ScriptExecutionStatus::Running)
        return;

    auto ports = MessagePort::entanglePorts(context, WTF::move(message.transferredPorts));
    if (scope.exception()) [[unlikely]] {
        RELEASE_ASSERT(vm->hasPendingTerminationException());
        return;
    }

    auto event = MessageEvent::create(*context.jsGlobalObject(), message.message.releaseNonNull(), {}, {}, {}, WTF::move(ports));
    dispatchEvent(event.event);
}

JSValue MessagePort::tryTakeMessage(JSGlobalObject* lexicalGlobalObject)
{
    if (!isEntangled())
        return jsUndefined();

    auto* context = scriptExecutionContext();
    if (!context)
        return jsUndefined();

    auto message = m_pipe->takeOne(m_side);
    if (!message)
        return jsUndefined();

    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto ports = MessagePort::entanglePorts(*context, WTF::move(message->transferredPorts));
    auto messagePtr = message->message.releaseNonNull();
    size_t memoryCost = messagePtr->memoryCost();
    auto value = messagePtr->deserialize(*lexicalGlobalObject, lexicalGlobalObject, WTF::move(ports), SerializationErrorMode::NonThrowing);
    RETURN_IF_EXCEPTION(scope, {});
    if (value.isEmpty())
        return {};
    auto* result = JSC::constructEmptyObject(lexicalGlobalObject);
    result->putDirect(vm, JSC::Identifier::fromString(vm, "message"_s), value);
    if (memoryCost)
        vm.heap.reportExtraMemoryAllocated(result, memoryCost);
    return result;
}

bool MessagePort::isListening() const
{
    return hasEventListeners(eventNames().messageEvent);
}

void MessagePort::dispatchEvent(Event& event)
{
    if (m_isDetached)
        return;
    EventTarget::dispatchEvent(event);
}

void MessagePort::contextDestroyed()
{
    // close() releases the jsRef() self-reference, which may be the last
    // strong ref if the JS wrapper was already swept. Protect across the
    // call so we can cleanly detach from the dying ScriptExecutionContext
    // first — otherwise ~ContextDestructionObserver() would call back into
    // it while it is mid-destruction.
    Ref protectedThis { *this };
    m_closeEventPending = false;
    m_closeEventDispatched = true;
    closeInternal(true);
    ContextDestructionObserver::contextDestroyed();
}

bool MessagePort::hasPendingActivity() const
{
    // Called from the GC thread concurrently with the mutator; must be
    // lockless. m_pipe is a Ref<> held for the port's whole lifetime, so
    // the dereference is always safe; state() and isOtherSideOpen() are
    // atomic loads. The plain bool reads can observe stale values but
    // cannot crash — at worst the wrapper is collected one cycle early
    // or late, which is the same tolerance as before this refactor.
    if (m_closeEventPending)
        return true;
    if (!scriptExecutionContext() || m_isDetached)
        return false;
    if (!m_hasMessageEventListener && !m_hasCloseEventListener)
        return false;

    uint64_t s = m_pipe->state(m_side);
    // Keep alive if there are messages already queued for us, or the peer
    // is still open and could send more.
    return MessagePortPipe::queuedCount(s) > 0 || m_pipe->isOtherSideOpen(m_side);
}

ExceptionOr<Vector<TransferredMessagePort>> MessagePort::disentanglePorts(Vector<RefPtr<MessagePort>>&& ports)
{
    if (ports.isEmpty())
        return Vector<TransferredMessagePort> {};

    HashSet<MessagePort*> seen;
    for (auto& port : ports) {
        if (!port || !port->isEntangled() || !seen.add(port.get()).isNewEntry)
            return Exception { DataCloneError };
    }

    return WTF::map(ports, [](auto& port) {
        return port->disentangle();
    });
}

Vector<RefPtr<MessagePort>> MessagePort::entanglePorts(ScriptExecutionContext& context, Vector<TransferredMessagePort>&& transferred)
{
    if (transferred.isEmpty())
        return {};

    return WTF::map(WTF::move(transferred), [&](TransferredMessagePort&& port) -> RefPtr<MessagePort> {
        return MessagePort::entangle(context, WTF::move(port));
    });
}

void MessagePort::onDidChangeListenerImpl(EventTarget& self, const AtomString& eventType, OnDidChangeListenerKind kind)
{
    if (eventType != eventNames().messageEvent)
        return;

    auto& port = static_cast<MessagePort&>(self);
    auto* context = port.scriptExecutionContext();
    switch (kind) {
    case Add:
        if (port.m_messageEventCount == 0 && context)
            context->refEventLoop();
        port.m_messageEventCount++;
        break;
    case Remove:
        port.m_messageEventCount--;
        if (port.m_messageEventCount == 0 && context)
            context->unrefEventLoop();
        break;
    case Clear:
        if (port.m_messageEventCount > 0 && context)
            context->unrefEventLoop();
        port.m_messageEventCount = 0;
        break;
    }
}

bool MessagePort::addEventListener(const AtomString& eventType, Ref<EventListener>&& listener, const AddEventListenerOptions& options)
{
    if (!EventTarget::addEventListener(eventType, WTF::move(listener), options))
        return false;
    if (eventType == eventNames().messageEvent) {
        m_hasMessageEventListener = true;
        if (!m_started) {
            start();
        } else if (isEntangled()) {
            if (auto* context = scriptExecutionContext())
                m_pipe->attach(m_side, context->identifier(), ThreadSafeWeakPtr<MessagePort> { *this });
        }
    } else if (eventType == eventNames().closeEvent) {
        m_hasCloseEventListener = true;
        if (isEntangled()) {
            if (auto* context = scriptExecutionContext())
                m_pipe->registerCloseContext(m_side, context->identifier(), ThreadSafeWeakPtr<MessagePort> { *this });
        }
    }
    return true;
}

bool MessagePort::removeEventListener(const AtomString& eventType, EventListener& listener, const EventListenerOptions& options)
{
    auto result = EventTarget::removeEventListener(eventType, listener, options);
    if (!hasEventListeners(eventNames().messageEvent))
        m_hasMessageEventListener = false;
    if (!hasEventListeners(eventNames().closeEvent)) {
        m_hasCloseEventListener = false;
        if (isEntangled())
            m_pipe->unregisterCloseContext(m_side);
    }
    return result;
}

WebCoreOpaqueRoot root(MessagePort* port)
{
    return WebCoreOpaqueRoot { port };
}

void MessagePort::jsRef(JSGlobalObject* lexicalGlobalObject)
{
    // A closed or transferred-away port can never receive messages again, so
    // taking a self-ref (and an event-loop ref) here would only leak:
    // close()/disentangle() have already run and nothing will ever release a
    // ref taken afterwards.
    if (!isEntangled())
        return;

    if (!m_hasRef) {
        m_hasRef = true;
        ref();
        Bun__eventLoop__incrementRefConcurrently(WebCore::clientData(lexicalGlobalObject->vm())->bunVM, 1);
    }
}

void MessagePort::jsUnref(JSGlobalObject* lexicalGlobalObject)
{
    if (m_hasRef) {
        m_hasRef = false;
        deref();
        Bun__eventLoop__incrementRefConcurrently(WebCore::clientData(lexicalGlobalObject->vm())->bunVM, -1);
    }
}

} // namespace WebCore
