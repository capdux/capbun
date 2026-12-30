#include "JSNodeHTTPServerSocket.h"
#include "JSNodeHTTPServerSocketPrototype.h"
#include "AsyncContextFrame.h"
#include "ZigGlobalObject.h"
#include "ZigGeneratedClasses.h"
#include "DOMIsoSubspaces.h"
#include "ScriptExecutionContext.h"
#include "helpers.h"
#include "JSSocketAddressDTO.h"
#include <JavaScriptCore/TopExceptionScope.h>
#include <JavaScriptCore/JSCJSValueInlines.h>
#include <JavaScriptCore/VMTrapsInlines.h>
#include <wtf/text/WTFString.h>
#include <bun-uws/src/App.h>

extern "C" void Bun__NodeHTTPResponse_setClosed(void* zigResponse);
extern "C" void Bun__NodeHTTPResponse_setSocketDestroyed(void* zigResponse);
extern "C" void Bun__NodeHTTPResponse_onClose(void* zigResponse, JSC::EncodedJSValue jsValue);
extern "C" void Bun__NodeHTTPResponse_markDisplaced(void* zigResponse);
extern "C" void Bun__NodeHTTPResponse_markUpgradedDisplaced(void* zigResponse);
extern "C" bool Bun__NodeHTTPResponse_activatePipeline(void* zigResponse, bool isConnectionClose, bool fromAncientRequest);
extern "C" bool Bun__NodeHTTPResponse_isClosedOrCompleted(void* zigResponse);
extern "C" void Bun__NodeHTTPResponse_setHasRawSocketWrite(void* zigResponse, bool pending);
extern "C" void us_socket_free_stream_buffer(us_socket_stream_buffer_t* streamBuffer);
extern "C" uint64_t uws_res_get_remote_address_info(void* res, const char** dest, int* port, bool* is_ipv6);
extern "C" uint64_t uws_res_get_local_address_info(void* res, const char** dest, int* port, bool* is_ipv6);
extern "C" EncodedJSValue us_socket_buffered_js_write(void* socket, bool is_ssl, bool ended, us_socket_stream_buffer_t* streamBuffer, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue data, JSC::EncodedJSValue encoding);
extern "C" int us_socket_is_ssl_handshake_finished(struct us_socket_t* s);
extern "C" int us_socket_ssl_handshake_callback_has_fired(struct us_socket_t* s);

namespace Bun {

using namespace JSC;
using namespace WebCore;

static void callStoredCallback(Zig::GlobalObject* globalObject, JSObject* callback, JSValue thisValue, const ArgList& args)
{
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm());
    AsyncContextFrame::call(globalObject, callback, thisValue, args);
    if (auto* exception = scope.exception()) {
        (void)scope.tryClearException();
        globalObject->reportUncaughtExceptionAtEventLoop(globalObject, exception);
    }
}

const JSC::ClassInfo JSNodeHTTPServerSocket::s_info = { "NodeHTTPServerSocket"_s, &Base::s_info, nullptr, nullptr,
    CREATE_METHOD_TABLE(JSNodeHTTPServerSocket) };

JSNodeHTTPServerSocket* JSNodeHTTPServerSocket::create(JSC::VM& vm, JSC::Structure* structure, us_socket_t* socket, bool is_ssl, WebCore::JSNodeHTTPResponse* response)
{
    if (socket && us_socket_is_closed(socket)) {
        // dont attach closed socket because the callback will never be called
        socket = nullptr;
    }
    auto* object = new (JSC::allocateCell<JSNodeHTTPServerSocket>(vm)) JSNodeHTTPServerSocket(vm, structure, socket, is_ssl, response);
    object->finishCreation(vm);
    return object;
}

JSNodeHTTPServerSocket* JSNodeHTTPServerSocket::create(JSC::VM& vm, Zig::GlobalObject* globalObject, us_socket_t* socket, bool is_ssl, WebCore::JSNodeHTTPResponse* response)
{
    auto* structure = globalObject->m_JSNodeHTTPServerSocketStructure.getInitializedOnMainThread(globalObject);
    return create(vm, structure, socket, is_ssl, response);
}

template<bool SSL>
void JSNodeHTTPServerSocket::clearSocketData(bool upgraded, us_socket_t* socket)
{
    if (upgraded) {
        auto* webSocket = (uWS::WebSocketData*)us_socket_ext(socket);
        webSocket->socketData = nullptr;
    } else {
        auto* httpResponseData = (uWS::HttpResponseData<SSL>*)us_socket_ext(socket);
        httpResponseData->socketData = nullptr;
    }
}

template<bool SSL>
static void flushPartialResponseBeforeClose(us_socket_t* socket)
{
    auto* httpResponseData = reinterpret_cast<uWS::HttpResponseData<SSL>*>(us_socket_ext(socket));
    if ((httpResponseData->state & uWS::HttpResponseData<SSL>::HTTP_WRITE_CALLED)
        && !(httpResponseData->state & uWS::HttpResponseData<SSL>::HTTP_END_CALLED)) {
        reinterpret_cast<uWS::AsyncSocket<SSL>*>(socket)->uncork();
    }
}

void JSNodeHTTPServerSocket::close()
{
    if (socket) {
        if (!upgraded && !us_socket_is_closed(socket) && !us_socket_is_shut_down(socket)) {
            if (is_ssl) {
                auto* res = reinterpret_cast<uWS::HttpResponse<true>*>(socket);
                if (res->isParsingThis()) {
                    if (auto* resp = this->currentResponseObject.get(); resp != nullptr && resp->m_ctx != nullptr) {
                        Bun__NodeHTTPResponse_setSocketDestroyed(resp->m_ctx);
                    }
                    res->deferForceClose();
                    return;
                }
                flushPartialResponseBeforeClose<true>(socket);
            } else {
                auto* res = reinterpret_cast<uWS::HttpResponse<false>*>(socket);
                if (res->isParsingThis()) {
                    if (auto* resp = this->currentResponseObject.get(); resp != nullptr && resp->m_ctx != nullptr) {
                        Bun__NodeHTTPResponse_setSocketDestroyed(resp->m_ctx);
                    }
                    res->deferForceClose();
                    return;
                }
                flushPartialResponseBeforeClose<false>(socket);
            }
        }
        us_socket_close(socket, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
    }
}

void JSNodeHTTPServerSocket::pause()
{
    if (!isClosed() && socket) {
        us_socket_pause(socket);
    }
}

void JSNodeHTTPServerSocket::resume()
{
    if (!isClosed() && socket) {
        us_socket_resume(socket);
    }
}

bool JSNodeHTTPServerSocket::isClosed() const
{
    return !socket || us_socket_is_closed(socket);
}

bool JSNodeHTTPServerSocket::isAuthorized() const
{
    // is secure means that tls was established successfully
    if (!is_ssl || !socket)
        return false;

    // Check if the handshake callback has fired. If so, use the isAuthorized flag
    // which reflects the actual certificate verification result.
    if (us_socket_ssl_handshake_callback_has_fired(socket)) {
        auto* httpResponseData = reinterpret_cast<uWS::HttpResponseData<true>*>(us_socket_ext(socket));
        if (!httpResponseData)
            return false;
        return httpResponseData->isAuthorized;
    }

    // The handshake callback hasn't fired yet, but we're in an HTTP handler,
    // which means we received HTTP data. Check if the TLS handshake has actually
    // completed using OpenSSL's state (SSL_is_init_finished).
    //
    // If the handshake is complete but the callback hasn't fired, we're in a race
    // condition. The callback will fire shortly and either:
    // 1. Set isAuthorized = true (success)
    // 2. Close the socket (if rejectUnauthorized and verification failed)
    //
    // Since we're in an HTTP handler and the socket isn't closed, we can safely
    // assume the handshake will succeed. If it fails, the socket will be closed
    // and subsequent operations will fail appropriately.
    return us_socket_is_ssl_handshake_finished(socket);
}

JSNodeHTTPServerSocket::~JSNodeHTTPServerSocket()
{
    if (socket) {
        if (is_ssl) {
            clearSocketData<true>(this->upgraded, socket);
        } else {
            clearSocketData<false>(this->upgraded, socket);
        }
    }
    us_socket_free_stream_buffer(&streamBuffer);
}

JSNodeHTTPServerSocket::JSNodeHTTPServerSocket(JSC::VM& vm, JSC::Structure* structure, us_socket_t* socket, bool is_ssl, WebCore::JSNodeHTTPResponse* response)
    : JSC::JSDestructibleObject(vm, structure)
    , socket(socket)
    , is_ssl(is_ssl)
    , currentResponseObject(response, JSC::WriteBarrierEarlyInit)
{
}

void JSNodeHTTPServerSocket::detach()
{
    this->m_duplex.clear();
    this->currentResponseObject.clear();
    this->clearPipelinedResponses();
    this->strongThis.clear();
}

void JSNodeHTTPServerSocket::enqueuePipelinedResponse(JSC::VM& vm, WebCore::JSNodeHTTPResponse* response)
{
    if (!response)
        return;
    this->pipelineQueue.append(JSC::WriteBarrier<WebCore::JSNodeHTTPResponse>(vm, this, response));
}

void JSNodeHTTPServerSocket::clearPipelinedResponses()
{
    for (auto& entry : this->pipelineQueue) {
        if (auto* res = entry.get(); res != nullptr && res->m_ctx != nullptr) {
            if (this->upgraded) {
                Bun__NodeHTTPResponse_markUpgradedDisplaced(res->m_ctx);
            } else {
                Bun__NodeHTTPResponse_markDisplaced(res->m_ctx);
            }
        }
    }
    this->pipelineQueue.clear();
}

bool JSNodeHTTPServerSocket::startPipelinedResponse(JSC::VM& vm, WebCore::JSNodeHTTPResponse* response, bool isConnectionClose, bool fromAncientRequest)
{
    if (!response || !response->m_ctx || this->isClosed() || this->upgraded) {
        return false;
    }

    while (!this->pipelineQueue.isEmpty()) {
        auto* head = this->pipelineQueue.first().get();
        if (head == response) {
            this->pipelineQueue.removeAt(0);
            if (auto* prev = this->currentResponseObject.get(); prev != nullptr && prev != response && prev->m_ctx != nullptr) {
                Bun__NodeHTTPResponse_markDisplaced(prev->m_ctx);
            }
            if (!Bun__NodeHTTPResponse_activatePipeline(response->m_ctx, isConnectionClose, fromAncientRequest)) {
                return false;
            }
            this->currentResponseObject.set(vm, this, response);
            return true;
        }
        if (!head || !head->m_ctx || Bun__NodeHTTPResponse_isClosedOrCompleted(head->m_ctx)) {
            this->pipelineQueue.removeAt(0);
            continue;
        }
        return false;
    }
    return false;
}

void JSNodeHTTPServerSocket::onClose(int closeReason)
{
    this->socket = nullptr;
    if (auto* res = this->currentResponseObject.get(); res != nullptr && res->m_ctx != nullptr) {
        Bun__NodeHTTPResponse_setClosed(res->m_ctx);
    }
    this->clearPipelinedResponses();

    // This function can be called during GC!
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(this->globalObject());
    if (!functionToCallOnClose) {
        if (auto* res = this->currentResponseObject.get(); res != nullptr && res->m_ctx != nullptr) {
            Bun__NodeHTTPResponse_onClose(res->m_ctx, JSValue::encode(res));
        }
        this->detach();
        return;
    }

    WebCore::ScriptExecutionContext* scriptExecutionContext = globalObject->scriptExecutionContext();

    if (scriptExecutionContext) {
        auto& vm = globalObject->vm();
        scriptExecutionContext->postTask([protectedThis = JSC::Strong<JSNodeHTTPServerSocket>(vm, this), closeReason](ScriptExecutionContext& context) {
            auto* globalObject = defaultGlobalObject(context.globalObject());
            auto* thisObject = protectedThis.get();
            auto* callbackObject = thisObject->functionToCallOnClose.get();
            if (!callbackObject) {
                if (auto* res = thisObject->currentResponseObject.get(); res != nullptr && res->m_ctx != nullptr) {
                    Bun__NodeHTTPResponse_onClose(res->m_ctx, JSValue::encode(res));
                }
                thisObject->detach();
                return;
            }
            MarkedArgumentBuffer args;
            args.append(JSC::jsNumber(closeReason));
            EnsureStillAliveScope ensureStillAlive(thisObject);

            if (globalObject->scriptExecutionStatus(globalObject, thisObject) == ScriptExecutionStatus::Running) {
                callStoredCallback(globalObject, callbackObject, thisObject, args);

                if (auto* res = thisObject->currentResponseObject.get(); res != nullptr && res->m_ctx != nullptr) {
                    Bun__NodeHTTPResponse_onClose(res->m_ctx, JSValue::encode(res));
                }
            }
            thisObject->detach();
        });
    } else {
        if (auto* res = this->currentResponseObject.get(); res != nullptr && res->m_ctx != nullptr) {
            Bun__NodeHTTPResponse_onClose(res->m_ctx, JSValue::encode(res));
        }
        this->detach();
    }
}

void JSNodeHTTPServerSocket::onDrain()
{
    // This function can be called during GC!
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(this->globalObject());
    if (!functionToCallOnDrain) {
        return;
    }

    auto bufferedSize = this->streamBuffer.bufferedSize();
    if (bufferedSize > 0) {
        if (!this->socket) {
            return;
        }
        auto* globalObject = defaultGlobalObject(this->globalObject());
        auto scope = DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm());
        us_socket_buffered_js_write(this->socket, this->is_ssl, this->ended, &this->streamBuffer, globalObject, JSValue::encode(JSC::jsUndefined()), JSValue::encode(JSC::jsUndefined()));
        if (auto* exception = scope.exception()) {
            (void)scope.tryClearException();
            globalObject->reportUncaughtExceptionAtEventLoop(globalObject, exception);
            return;
        }
        bufferedSize = this->streamBuffer.bufferedSize();

        if (bufferedSize > 0) {
            // need to drain more
            return;
        }
    }
    if (auto* resp = this->currentResponseObject.get(); resp != nullptr && resp->m_ctx != nullptr) {
        Bun__NodeHTTPResponse_setHasRawSocketWrite(resp->m_ctx, false);
    }
    WebCore::ScriptExecutionContext* scriptExecutionContext = globalObject->scriptExecutionContext();

    if (scriptExecutionContext) {
        auto& vm = globalObject->vm();
        scriptExecutionContext->postTask([protectedThis = JSC::Strong<JSNodeHTTPServerSocket>(vm, this)](ScriptExecutionContext& context) {
            auto* globalObject = defaultGlobalObject(context.globalObject());
            auto* thisObject = protectedThis.get();
            auto* callbackObject = thisObject->functionToCallOnDrain.get();
            if (!callbackObject) {
                return;
            }
            MarkedArgumentBuffer args;
            EnsureStillAliveScope ensureStillAlive(thisObject);

            if (globalObject->scriptExecutionStatus(globalObject, thisObject) == ScriptExecutionStatus::Running) {
                callStoredCallback(globalObject, callbackObject, thisObject, args);
            }
        });
    }
}

void JSNodeHTTPServerSocket::onData(const char* data, int length, bool last)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(this->globalObject());
    auto* callbackObject = functionToCallOnData.get();
    if (!callbackObject) {
        return;
    }

    WebCore::ScriptExecutionContext* scriptExecutionContext = globalObject->scriptExecutionContext();
    if (!scriptExecutionContext) {
        return;
    }

    auto& vm = globalObject->vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    JSC::JSUint8Array* buffer = WebCore::createBuffer(globalObject, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data), length));
    auto chunk = JSC::JSValue(buffer);
    if (auto* exception = scope.exception()) {
        (void)scope.tryClearException();
        globalObject->reportUncaughtExceptionAtEventLoop(globalObject, exception);
        return;
    }

    if (vm.heap.currentThreadIsDoingGCWork()) {
        gcProtect(chunk);
        scriptExecutionContext->postTask([protectedThis = JSC::Strong<JSNodeHTTPServerSocket>(vm, this), chunk = chunk, last = last](ScriptExecutionContext& context) {
            auto* globalObject = defaultGlobalObject(context.globalObject());
            auto* thisObject = protectedThis.get();
            auto* callbackObject = thisObject->functionToCallOnData.get();
            EnsureStillAliveScope ensureChunkStillAlive(chunk);
            gcUnprotect(chunk);
            if (!callbackObject) {
                return;
            }

            MarkedArgumentBuffer args;
            args.append(chunk);
            args.append(JSC::jsBoolean(last));
            EnsureStillAliveScope ensureStillAlive(thisObject);

            if (globalObject->scriptExecutionStatus(globalObject, thisObject) == ScriptExecutionStatus::Running) {
                callStoredCallback(globalObject, callbackObject, thisObject, args);
            }
        });
        return;
    }

    MarkedArgumentBuffer args;
    args.append(chunk);
    args.append(JSC::jsBoolean(last));
    EnsureStillAliveScope ensureStillAlive(this);
    EnsureStillAliveScope ensureChunkStillAlive(chunk);

    if (globalObject->scriptExecutionStatus(globalObject, this) == ScriptExecutionStatus::Running) {
        callStoredCallback(globalObject, callbackObject, this, args);
    }
}

void JSNodeHTTPServerSocket::onHeadersStart()
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(this->globalObject());
    auto* callbackObject = functionToCallOnHeadersStart.get();
    if (!callbackObject) {
        return;
    }

    WebCore::ScriptExecutionContext* scriptExecutionContext = globalObject->scriptExecutionContext();
    if (!scriptExecutionContext) {
        return;
    }

    auto& vm = globalObject->vm();
    if (vm.heap.currentThreadIsDoingGCWork()) {
        scriptExecutionContext->postTask([protectedThis = JSC::Strong<JSNodeHTTPServerSocket>(vm, this)](ScriptExecutionContext& context) {
            auto* globalObject = defaultGlobalObject(context.globalObject());
            auto* thisObject = protectedThis.get();
            auto* callbackObject = thisObject->functionToCallOnHeadersStart.get();
            if (!callbackObject) {
                return;
            }

            MarkedArgumentBuffer args;
            EnsureStillAliveScope ensureStillAlive(thisObject);

            if (globalObject->scriptExecutionStatus(globalObject, thisObject) == ScriptExecutionStatus::Running) {
                callStoredCallback(globalObject, callbackObject, thisObject, args);
            }
        });
        return;
    }

    MarkedArgumentBuffer args;
    EnsureStillAliveScope ensureStillAlive(this);

    if (globalObject->scriptExecutionStatus(globalObject, this) == ScriptExecutionStatus::Running) {
        callStoredCallback(globalObject, callbackObject, this, args);
    }
}

void JSNodeHTTPServerSocket::onEnd()
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(this->globalObject());
    auto* callbackObject = functionToCallOnEnd.get();
    if (!callbackObject) {
        return;
    }

    WebCore::ScriptExecutionContext* scriptExecutionContext = globalObject->scriptExecutionContext();
    if (!scriptExecutionContext) {
        return;
    }

    auto& vm = globalObject->vm();
    if (vm.heap.currentThreadIsDoingGCWork()) {
        scriptExecutionContext->postTask([protectedThis = JSC::Strong<JSNodeHTTPServerSocket>(vm, this)](ScriptExecutionContext& context) {
            auto* globalObject = defaultGlobalObject(context.globalObject());
            auto* thisObject = protectedThis.get();
            auto* callbackObject = thisObject->functionToCallOnEnd.get();
            if (!callbackObject) {
                return;
            }

            MarkedArgumentBuffer args;
            EnsureStillAliveScope ensureStillAlive(thisObject);

            if (globalObject->scriptExecutionStatus(globalObject, thisObject) == ScriptExecutionStatus::Running) {
                callStoredCallback(globalObject, callbackObject, thisObject, args);
            }
        });
        return;
    }

    MarkedArgumentBuffer args;
    EnsureStillAliveScope ensureStillAlive(this);

    if (globalObject->scriptExecutionStatus(globalObject, this) == ScriptExecutionStatus::Running) {
        callStoredCallback(globalObject, callbackObject, this, args);
    }
}

JSC::Structure* JSNodeHTTPServerSocket::createStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject)
{
    auto* structure = JSC::Structure::create(vm, globalObject, globalObject->objectPrototype(), JSC::TypeInfo(JSC::ObjectType, StructureFlags), JSNodeHTTPServerSocketPrototype::info());
    auto* prototype = JSNodeHTTPServerSocketPrototype::create(vm, structure);
    return JSC::Structure::create(vm, globalObject, prototype, JSC::TypeInfo(JSC::ObjectType, StructureFlags), info());
}

void JSNodeHTTPServerSocket::finishCreation(JSC::VM& vm)
{
    Base::finishCreation(vm);
}

template<typename Visitor>
void JSNodeHTTPServerSocket::visitChildrenImpl(JSCell* cell, Visitor& visitor)
{
    JSNodeHTTPServerSocket* fn = uncheckedDowncast<JSNodeHTTPServerSocket>(cell);
    ASSERT_GC_OBJECT_INHERITS(fn, info());
    Base::visitChildren(fn, visitor);

    visitor.append(fn->currentResponseObject);
    visitor.append(fn->functionToCallOnClose);
    visitor.append(fn->functionToCallOnDrain);
    visitor.append(fn->functionToCallOnData);
    visitor.append(fn->functionToCallOnHeadersStart);
    visitor.append(fn->functionToCallOnEnd);
    visitor.append(fn->m_remoteAddress);
    visitor.append(fn->m_localAddress);
    visitor.append(fn->m_duplex);
    for (auto& entry : fn->pipelineQueue) {
        visitor.append(entry);
    }
}

DEFINE_VISIT_CHILDREN(JSNodeHTTPServerSocket);

template<bool SSL>
static JSNodeHTTPServerSocket* getNodeHTTPServerSocket(us_socket_t* socket)
{
    if (!socket) {
        return nullptr;
    }
    auto* httpResponseData = (uWS::HttpResponseData<SSL>*)us_socket_ext(socket);
    if (!httpResponseData) {
        return nullptr;
    }
    return reinterpret_cast<JSNodeHTTPServerSocket*>(httpResponseData->socketData);
}

template<bool SSL>
static WebCore::JSNodeHTTPResponse* getNodeHTTPResponse(us_socket_t* socket)
{
    auto* serverSocket = getNodeHTTPServerSocket<SSL>(socket);
    if (!serverSocket) {
        return nullptr;
    }
    return serverSocket->currentResponseObject.get();
}

template<bool SSL>
static WebCore::JSNodeHTTPResponse* getNodeHTTPResponseByCtx(us_socket_t* socket, void* ctx)
{
    auto* serverSocket = getNodeHTTPServerSocket<SSL>(socket);
    if (!serverSocket) {
        return nullptr;
    }
    if (auto* current = serverSocket->currentResponseObject.get(); current && current->m_ctx == ctx) {
        return current;
    }
    for (auto& entry : serverSocket->pipelineQueue) {
        if (auto* res = entry.get(); res && res->m_ctx == ctx) {
            return res;
        }
    }
    return nullptr;
}

extern "C" JSC::EncodedJSValue Bun__getNodeHTTPResponseThisValue(bool is_ssl, us_socket_t* socket)
{
    if (is_ssl) {
        return JSValue::encode(getNodeHTTPResponse<true>(socket));
    }
    return JSValue::encode(getNodeHTTPResponse<false>(socket));
}

extern "C" JSC::EncodedJSValue Bun__getNodeHTTPResponseThisValueByCtx(bool is_ssl, us_socket_t* socket, void* ctx)
{
    if (is_ssl) {
        return JSValue::encode(getNodeHTTPResponseByCtx<true>(socket, ctx));
    }
    return JSValue::encode(getNodeHTTPResponseByCtx<false>(socket, ctx));
}

extern "C" JSC::EncodedJSValue Bun__getNodeHTTPServerSocketThisValue(bool is_ssl, us_socket_t* socket)
{
    if (is_ssl) {
        return JSValue::encode(getNodeHTTPServerSocket<true>(socket));
    }
    return JSValue::encode(getNodeHTTPServerSocket<false>(socket));
}

extern "C" JSC::EncodedJSValue Bun__createNodeHTTPServerSocketForClientError(bool isSSL, us_socket_t* us_socket, Zig::GlobalObject* globalObject)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    RETURN_IF_EXCEPTION(scope, {});

    if (isSSL) {
        uWS::HttpResponse<true>* response = reinterpret_cast<uWS::HttpResponse<true>*>(us_socket);
        auto* currentSocketDataPtr = reinterpret_cast<JSC::JSCell*>(response->getHttpResponseData()->socketData);
        if (currentSocketDataPtr) {
            return JSValue::encode(currentSocketDataPtr);
        }
    } else {
        uWS::HttpResponse<false>* response = reinterpret_cast<uWS::HttpResponse<false>*>(us_socket);
        auto* currentSocketDataPtr = reinterpret_cast<JSC::JSCell*>(response->getHttpResponseData()->socketData);
        if (currentSocketDataPtr) {
            return JSValue::encode(currentSocketDataPtr);
        }
    }
    // socket without response because is not valid http
    JSNodeHTTPServerSocket* socket = JSNodeHTTPServerSocket::create(
        vm,
        globalObject->m_JSNodeHTTPServerSocketStructure.getInitializedOnMainThread(globalObject),
        us_socket,
        isSSL, nullptr);
    if (isSSL) {
        uWS::HttpResponse<true>* response = reinterpret_cast<uWS::HttpResponse<true>*>(us_socket);
        response->getHttpResponseData()->socketData = socket;
    } else {
        uWS::HttpResponse<false>* response = reinterpret_cast<uWS::HttpResponse<false>*>(us_socket);
        response->getHttpResponseData()->socketData = socket;
    }
    RETURN_IF_EXCEPTION(scope, {});
    if (socket) {
        socket->strongThis.set(vm, socket);
        return JSValue::encode(socket);
    }

    return JSValue::encode(JSC::jsNull());
}

JSC::Structure* createNodeHTTPServerSocketStructure(JSC::VM& vm, JSC::JSGlobalObject* globalObject)
{
    return JSNodeHTTPServerSocket::createStructure(vm, globalObject);
}

} // namespace Bun

extern "C" NEVER_INLINE void Bun__NodeHTTPServerSocket__close(us_socket_t* socket, bool ssl, int code)
{
    auto* serverSocket = ssl ? Bun::getNodeHTTPServerSocket<true>(socket) : Bun::getNodeHTTPServerSocket<false>(socket);
    if (!serverSocket) return;
    if (code == LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET) {
        us_socket_close(socket, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, nullptr);
        return;
    }
    serverSocket->close();
}

extern "C" NEVER_INLINE void Bun__NodeHTTPServerSocket__write(us_socket_t* socket, bool ssl, const uint8_t* data, size_t len)
{
    auto* serverSocket = ssl ? Bun::getNodeHTTPServerSocket<true>(socket) : Bun::getNodeHTTPServerSocket<false>(socket);
    if (!serverSocket || !data || len == 0) return;
    if (ssl) {
        reinterpret_cast<uWS::AsyncSocket<true>*>(socket)->write(reinterpret_cast<const char*>(data), static_cast<int>(len));
    } else {
        reinterpret_cast<uWS::AsyncSocket<false>*>(socket)->write(reinterpret_cast<const char*>(data), static_cast<int>(len));
    }
}

extern "C" NEVER_INLINE void Bun__NodeHTTPServerSocket__shutdown(us_socket_t* socket, bool ssl)
{
    auto* serverSocket = ssl ? Bun::getNodeHTTPServerSocket<true>(socket) : Bun::getNodeHTTPServerSocket<false>(socket);
    if (!serverSocket) return;
    if (ssl) {
        us_socket_shutdown(socket);
    } else {
        us_socket_shutdown(socket);
    }
}

extern "C" NEVER_INLINE void Bun__NodeHTTPServerSocket__setReadsPaused(us_socket_t* socket, bool ssl, bool paused)
{
    auto* serverSocket = ssl ? Bun::getNodeHTTPServerSocket<true>(socket) : Bun::getNodeHTTPServerSocket<false>(socket);
    if (!serverSocket || !socket || us_socket_is_closed(socket)) return;
    if (paused) {
        us_socket_pause(socket);
        us_socket_timeout(socket, 0);
    } else {
        us_socket_resume(socket);
    }
}

extern "C" int Bun__NodeHTTPServerSocket__getFd(JSC::JSGlobalObject*, JSC::EncodedJSValue value)
{
    auto* serverSocket = dynamicDowncast<Bun::JSNodeHTTPServerSocket>(JSC::JSValue::decode(value));
    if (!serverSocket || !serverSocket->socket || us_socket_is_closed(serverSocket->socket))
        return -1;
    return static_cast<int>(us_socket_get_fd(serverSocket->socket));
}

extern "C" void Bun__NodeHTTPServerSocket__detachAndCloseForIPC(JSC::JSGlobalObject*, JSC::EncodedJSValue value)
{
    auto* serverSocket = dynamicDowncast<Bun::JSNodeHTTPServerSocket>(JSC::JSValue::decode(value));
    if (!serverSocket)
        return;
    const bool hadPendingWrite = serverSocket->streamBuffer.bufferedSize() > 0;
    us_socket_t* socket = serverSocket->socket;
    serverSocket->socket = nullptr;
    if (socket && !us_socket_is_closed(socket)) {
        if (serverSocket->is_ssl) {
            Bun::JSNodeHTTPServerSocket::clearSocketData<true>(serverSocket->upgraded, socket);
        } else {
            Bun::JSNodeHTTPServerSocket::clearSocketData<false>(serverSocket->upgraded, socket);
        }
        auto fd = us_socket_get_fd(socket);
        us_socket_detach(socket);
#if defined(_WIN32)
        if (fd != LIBUS_SOCKET_ERROR)
            closesocket(fd);
#else
        if (fd >= 0)
            ::close(fd);
#endif
    }
    if (hadPendingWrite) {
        serverSocket->onClose(4);
        return;
    }
    serverSocket->detach();
}
