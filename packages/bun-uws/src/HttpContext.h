// clang-format off
/*
 * Authored by Alex Hultman, 2018-2020.
 * Intellectual property of third-party.

 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at

 *     http://www.apache.org/licenses/LICENSE-2.0

 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

/* This class defines the main behavior of HTTP and emits various events */

#include "Loop.h"
#include "HttpContextData.h"
#include "HttpResponseData.h"
#include "AsyncSocket.h"
#include "WebSocketData.h"
#include "SocketKinds.h"

#include <string>
#include <map>
#include <string_view>
#include <cstdio>
#include "MoveOnlyFunction.h"
#include "HttpParser.h"
#include <span>
#include <array>
#include <mutex>


namespace uWS {

template<bool> struct HttpResponse;

/* Real heap-allocated owner of one HTTP server's socket group + router state.
 * Replaces the old reinterpret_cast over us_socket_context_t — `group.ext`
 * points back to `this` so socket handlers recover the typed context via
 * `(HttpContext<SSL>*) us_socket_group_ext(us_socket_group(s))`. */
template <bool SSL>
struct HttpContext {
    template<bool> friend struct TemplatedApp;
    template<bool> friend struct HttpResponse;
private:
    HttpContext() = default;

    /* Embedded list-head for accepted sockets. The vtable is `httpVTable` below;
     * SSL_CTX comes from the listener, not from here. */
    us_socket_group_t group{};
    HttpContextData<SSL> data;

    /* fromSocket() / getSocketContextDataS() cast group.ext back to
     * HttpContext*; nothing else relies on offsetof(data), but pin group at 0
     * so a future base class or vptr doesn't quietly break the cast. */
    static void layoutAssert() {
        static_assert(!std::is_polymorphic_v<HttpContext>,
                      "HttpContext must stay non-polymorphic (group.ext = this)");
        static_assert(offsetof(HttpContext, group) == 0,
                      "HttpContext::fromSocket layout assumption broken");
    }

    /* Maximum delay allowed until an HTTP connection is terminated due to outstanding request or rejected data (slow loris protection) */
    static constexpr int HTTP_IDLE_TIMEOUT_S = 10;

    /* Minimum allowed receive throughput per second (clients uploading less than 16kB/sec get dropped) */
    static constexpr int HTTP_RECEIVE_THROUGHPUT_BYTES = 16 * 1024;

    /* Not constexpr — the ordinals are linked from Zig (`SocketKind.zig`
     * @export) so a reorder there can't silently mis-route us. Only ever read
     * at runtime (listen/adopt). */
    static unsigned char socketKind() { return SSL ? US_SOCKET_KIND_UWS_HTTP_TLS : US_SOCKET_KIND_UWS_HTTP; }

public:
    /* Such a socket no longer has an HttpResponseData. */
    static bool isClosedOrUpgraded(us_socket_t *s) {
        return us_socket_is_closed(s) || us_socket_kind(s) != socketKind();
    }

private:

public:
    us_socket_group_t *getSocketGroup() {
        return &group;
    }

    HttpContextData<SSL> *getSocketContextData() {
        return &data;
    }

    static HttpContext<SSL> *fromSocket(us_socket_t *s) {
        return (HttpContext<SSL> *) us_socket_group_ext(us_socket_group(s));
    }

    static HttpContextData<SSL> *getSocketContextDataS(us_socket_t *s) {
        return &fromSocket(s)->data;
    }

    static void onSSLError(us_socket_t *s, const char *code, const char *message) {
        if (!us_socket_is_closed(s)) {
            HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);
            if (httpContextData->onTlsClientError) {
                httpContextData->onTlsClientError(s, code, message);
            }
        }
    }

private:
    /* ── vtable handlers ─────────────────────────────────────────────────── */

    static void onHandshake(us_socket_t *s, int success, struct us_bun_verify_error_t verify_error, void * /*custom_data*/) {
        // if we are closing or already closed, we don't need to do anything
        if (!us_socket_is_closed(s)) {
            HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);
            // Set per-socket authorization status
            auto *httpResponseData = reinterpret_cast<HttpResponseData<SSL> *>(us_socket_ext(s));
            if (!success || (httpContextData->flags.rejectUnauthorized && verify_error.error != 0)) {
                if (!httpResponseData->inPreHandshakeFilter && httpContextData->onTlsClientError) {
                    const char *code = verify_error.code ? verify_error.code : "ERR_TLS_HANDSHAKE_FAILED";
                    const char *msg = verify_error.reason ? verify_error.reason : "TLS handshake failed";
                    httpContextData->onTlsClientError(s, code, msg);
                }
                // we failed to handshake, close the socket
                us_socket_close(s, 0, nullptr);
                return;
            }
            /* This bit backs node's `socket._secureEstablished` (via
             * JSNodeHTTPServerSocket::isAuthorized → handle.secureEstablished),
             * i.e. "TLS handshake completed", not "peer cert verified". A
             * server that doesn't requestCert will always see
             * verify_error.error != 0 (no client cert), so do NOT fold the
             * verify result in here — that would make every HTTPS request
             * report _secureEstablished = false. Peer-cert authorization is
             * surfaced separately (rejectUnauthorized above / tls.authorized). */
            httpResponseData->isAuthorized = success;

            /* Any connected socket should timeout until it has a request */
            httpResponseData->isIdle = true;
            ((HttpResponse<SSL> *) s)->resetTimeout();

            /* Call filter */
            httpResponseData->filteredOpen = true;
            for (auto &f : httpContextData->filterHandlers) {
                f((HttpResponse<SSL> *) s, 1);
            }

            if (httpContextData->onHttp2 && !us_socket_is_closed(s) && us_socket_alpn_is_h2(s)) {
                httpContextData->onHttp2(httpContextData->http2Context, s, nullptr, 0, 0);
                return;
            }
        }
    }

    static us_socket_t *onOpen(us_socket_t *s, int /*is_client*/, char * /*ip*/, int /*ip_length*/) {
        /* Init socket ext */
        auto *httpResponseData = new (us_socket_ext(s)) HttpResponseData<SSL>;
        httpResponseData->isIdle = !SSL;
        /* Any connected socket should timeout until it has a request */
        ((HttpResponse<SSL> *) s)->resetTimeout();
        s->flags.allow_half_open = 1;
        s->no_defer_eof_on_pause = 1;

        if (!SSL) {
            /* Call filter */
            HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);
            ((AsyncSocketData<SSL> *) us_socket_ext(s))->filteredOpen = true;
            for (auto &f : httpContextData->filterHandlers) {
                f((HttpResponse<SSL> *) s, 1);
            }
        } else {
            /* Pre-handshake filter check (e.g. blockList) before TLS handshake */
            HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);
            httpResponseData->filteredOpen = true;
            httpResponseData->inPreHandshakeFilter = true;
            for (auto &f : httpContextData->filterHandlers) {
                f((HttpResponse<SSL> *) s, 0);
                if (us_socket_is_closed(s)) {
                    return s;
                }
            }
            httpResponseData->inPreHandshakeFilter = false;
        }

        return s;
    }

    static us_socket_t *onClose(us_socket_t *s, int code, void * /*reason*/) {
        ((AsyncSocket<SSL> *)s)->uncorkWithoutSending();

        /* Get socket ext */
        auto *httpResponseData = reinterpret_cast<HttpResponseData<SSL> *>(us_socket_ext(s));


        /* Call filter */
        HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);

        if(httpResponseData && httpResponseData->isConnectRequest) {
            if (httpResponseData->socketData && httpContextData->onSocketData) {
                httpContextData->onSocketData(httpResponseData->socketData, SSL, s, "", 0, true);
            }
            if(httpResponseData->inStream) {
                httpResponseData->inStream(reinterpret_cast<HttpResponse<SSL> *>(s), "", 0, true, httpResponseData->userData);
                httpResponseData->inStream = nullptr;
            }
        }


        if (httpResponseData->filteredOpen) {
            for (auto &f : httpContextData->filterHandlers) {
                f((HttpResponse<SSL> *) s, -1);
            }
        }

        if (httpResponseData->socketData && httpContextData->onSocketClosed) {
            int closeReason = 0;
            if (code != LIBUS_SOCKET_CLOSE_CODE_CLEAN_SHUTDOWN
                && code != LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET
                && code != LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN) {
                closeReason = 3;
            } else if (httpResponseData->state & HttpResponseData<SSL>::HTTP_NODE_RECEIVED_FIN) {
                closeReason = (httpResponseData->state & HttpResponseData<SSL>::HTTP_NODE_EOF_PARSE_ERROR) ? 2 : 1;
            }
            httpContextData->onSocketClosed(httpResponseData->socketData, SSL, s, closeReason);
        }
        /* Signal broken HTTP request only if we have a pending request */
        if (httpResponseData->onAborted != nullptr && httpResponseData->userData != nullptr) {
            httpResponseData->onAborted((HttpResponse<SSL> *)s, httpResponseData->userData);
        }


        /* Destruct socket ext */
        httpResponseData->~HttpResponseData<SSL>();

        return s;
    }

    static us_socket_t *onData(us_socket_t *s, char *data, int length) {
        // ref the socket to make sure we process it entirely before it is closed
        us_socket_ref(s);

        // total overhead is about 210k down to 180k
        // ~210k req/sec is the original perf with write in data
        // ~200k req/sec is with cork and formatting
        // ~190k req/sec is with http parsing
        // ~180k - 190k req/sec is with varying routing

        HttpContextData<SSL> *httpContextData = getSocketContextDataS(s);

        /* Do not accept any data while in shutdown state unless half-open is allowed */
        if (us_socket_is_shut_down((us_socket_t *) s) && !s->flags.allow_half_open) {
            /* Balance the us_socket_ref above — every other return path
             * reaches the unref via returnedData. */
            us_socket_unref(s);
            return s;
        }

        HttpResponseData<SSL> *httpResponseData = (HttpResponseData<SSL> *) us_socket_ext(s);
        std::string h2Replay;

        if constexpr (!SSL) {
            if (httpContextData->onHttp2 && !httpResponseData->socketData && httpResponseData->h2PrefaceMatched < 24 && httpResponseData->inStream == nullptr) {
                static constexpr std::string_view kH2Preface = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
                unsigned prevMatched = httpResponseData->h2PrefaceMatched;
                unsigned matched = prevMatched;
                int consumed = 0;
                while (matched < 24 && consumed < length && data[consumed] == kH2Preface[matched]) {
                    matched++;
                    consumed++;
                }
                if (matched == 24) {
                    us_socket_t *ns = httpContextData->onHttp2(httpContextData->http2Context, s, data + consumed, length - consumed, 24);
                    us_socket_unref(s);
                    return ns;
                }
                if (consumed == length && matched > 0) {
                    httpResponseData->h2PrefaceMatched = (unsigned char) matched;
                    httpResponseData->isIdle = false;
                    us_socket_unref(s);
                    return s;
                }
                if (!httpContextData->allowHttp1) {
                    static constexpr std::string_view k505 = "HTTP/1.1 505 HTTP Version Not Supported\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
                    us_socket_write(s, k505.data(), (int) k505.size());
                    us_socket_unref(s);
                    return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
                }
                httpResponseData->h2PrefaceMatched = 24;
                if (prevMatched > 0) {
                    h2Replay.reserve(prevMatched + (size_t) length);
                    h2Replay.append(kH2Preface.data(), prevMatched);
                    h2Replay.append(data, (size_t) length);
                    data = h2Replay.data();
                    length = (int) h2Replay.size();
                }
            }
        } else if (httpContextData->onHttp2 && !httpContextData->allowHttp1 && !httpResponseData->socketData && httpResponseData->inStream == nullptr) {
            static constexpr std::string_view k505 = "HTTP/1.1 505 HTTP Version Not Supported\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
            us_socket_write(s, k505.data(), (int) k505.size());
            us_socket_unref(s);
            return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
        }

        if (!httpResponseData->socketData
            && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) != 0
            && !httpResponseData->hasIncompleteMessage()
            && httpResponseData->inStream == nullptr) {
            httpResponseData->parkBytes(data, (size_t) length);
            if (httpResponseData->parkedRequestBytes.size() >= LIBUS_RECV_BUFFER_LENGTH) {
                if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) != 0
                    && (httpResponseData->state & HttpResponseData<SSL>::HTTP_END_CALLED) == 0) {
                    us_socket_unref(s);
                    bool isOpenCloseDelimited =
                        (httpResponseData->fromAncientRequest || httpResponseData->closeDelimited)
                        && !(httpResponseData->state & HttpResponseData<SSL>::HTTP_WROTE_CONTENT_LENGTH_HEADER)
                        && !httpResponseData->noBodyStatus;
                    if (isOpenCloseDelimited) {
                        return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, nullptr);
                    }
                    us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
                    return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
                }
                us_socket_pause(s);
            }
            us_socket_unref(s);
            return s;
        }

        /* Cork this socket */
        ((AsyncSocket<SSL> *) s)->cork();

        /* Mark that we are inside the parser now */
        httpContextData->flags.isParsingHttp = true;
        httpContextData->parsingSocket = (us_socket_t *) s;
        httpResponseData->isIdle = false;

        // clients need to know the cursor after http parse, not servers!
        // how far did we read then? we need to know to continue with websocket parsing data? or?

        void *proxyParser = nullptr;
#ifdef UWS_WITH_PROXY
        proxyParser = &httpResponseData->proxyParser;
#endif

        /* The return value is entirely up to us to interpret. The HttpParser cares only for whether the returned value is DIFFERENT from passed user */

        const bool hadIncompleteHeaders = httpResponseData->hasIncompleteHeaders();
        bool dispatchedRequest = false;
        bool parkedTail = false;

        auto result = httpResponseData->consumePostPadded(httpContextData->maxHeaderSize, httpContextData->maxHeadersCount, httpResponseData->isConnectRequest, httpContextData->flags.requireHostHeader,httpContextData->flags.useStrictMethodValidation, httpContextData->flags.lenientHeaders, httpContextData->flags.lenientTransferEncoding, data, (unsigned int) length, s, proxyParser, [httpContextData, &dispatchedRequest, &parkedTail](void *s, HttpRequest *httpRequest) -> void * {

            HttpResponseData<SSL> *httpResponseData = (HttpResponseData<SSL> *) us_socket_ext((us_socket_t *) s);

            /* RFC 9112 9.6: a complete response marked this connection close
             * (a Connection: close response header, or HTTP/1.0). Run onData's
             * tail now: state reset below drops the mark. Latch first: a socket
             * that has not drained stays open, and the parser holds this request's
             * framing, so later bytes must not reach it. Before the timeout reset,
             * so that socket still times out. */
            if (httpResponseData->pendingForceClose) [[unlikely]] {
                return nullptr;
            }
            if (httpResponseData->isDrainingBeforeClose() || us_socket_is_shut_down((us_socket_t *) s)) [[unlikely]] {
                if (!httpResponseData->socketData) {
                    httpResponseData->sawConnectionClose = true;
                }
                us_socket_unref((us_socket_t *) s);
                ((AsyncSocket<SSL> *) s)->uncork();
                ((HttpResponse<SSL> *) s)->closeIfDoneAndMarked(httpResponseData);
                return nullptr;
            }

            /* For every request we reset the timeout and hang until user makes action */
            /* Warning: if we are in shutdown state, resetting the timer is a security issue! */
            us_socket_timeout((us_socket_t *) s, 0);

            /* Reset httpResponse */
            const bool isPipelinedOnNodeSocket = (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) != 0 && httpResponseData->socketData != nullptr;
            if (!isPipelinedOnNodeSocket) {
                httpResponseData->offset = 0;

                /* Are we not ready for another request yet? Terminate the connection.
                 * Important for denying async pipelining until, if ever, we want to support it.
                 * Otherwise requests can get mixed up on the same connection. We still support sync pipelining. */
                if (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) {
                    /* Responses that completed earlier in this read can still
                     * sit in the cork buffer. close() sends them first. */
                    ((AsyncSocket<SSL> *) s)->close();
                    return nullptr;
                }

                /* Mark pending request and emit it */
                httpResponseData->state = (httpResponseData->state & HttpResponseData<SSL>::HTTP_CONNECTION_SCOPED) | HttpResponseData<SSL>::HTTP_RESPONSE_PENDING;
                httpResponseData->isIdle = false;


                /* Mark this response as connectionClose if ancient or connection: close */
                if (httpRequest->isAncient()
                    || httpRequest->hasConnectionClose(httpContextData->flags.isNodeHTTPServer)
                    || httpResponseData->sawConnectionClose
                    || (!httpResponseData->socketData && httpResponseData->isConnectRequest)) {
                    httpResponseData->state |= HttpResponseData<SSL>::HTTP_CONNECTION_CLOSE;
                }

                httpResponseData->fromAncientRequest = httpRequest->isAncient();
                httpResponseData->closeDelimited = false;
                httpResponseData->noBodyStatus = false;
                httpResponseData->wroteConnectionHeader = false;
                httpResponseData->isUpgradeRequest = httpRequest->isUpgradeRequest();
            }

            /* Bun.serve: every request of this read is dispatched corked, not only
             * the first. A response to an earlier request can release the cork
             * taken above. */
            if (!httpResponseData->socketData) {
                ((AsyncSocket<SSL> *) s)->cork();
            }

            /* Select the router based on SNI (only possible for SSL) */
            auto *selectedRouter = &httpContextData->router;
            if constexpr (SSL) {
                void *domainRouter = us_socket_server_name_userdata((struct us_socket_t *) s);
                if (domainRouter) {
                    selectedRouter = (decltype(selectedRouter)) domainRouter;
                }
            }

            /* Route the method and URL */
            dispatchedRequest = true;
            selectedRouter->getUserData() = {(HttpResponse<SSL> *) s, httpRequest};
            httpRequest->setYield(false);
            if (!selectedRouter->route(httpRequest->getCaseSensitiveMethod(), httpRequest->getUrl())) {
                /* We have to force close this socket as we have no handler for it */
                if (httpRequest->getYield()) {
                    static constexpr char response404[] = "HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
                    us_socket_write((us_socket_t *) s, response404, (int) (sizeof(response404) - 1));
                } else {
                    static constexpr char response501[] = "HTTP/1.1 501 Not Implemented\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
                    us_socket_write((us_socket_t *) s, response501, (int) (sizeof(response501) - 1));
                }
                us_socket_close((us_socket_t *) s, 0, nullptr);
                return nullptr;
            }

            /* First of all we need to check if this socket was deleted due to upgrade or closed */
            if (httpContextData->upgradedWebSocket || isClosedOrUpgraded((us_socket_t *) s) || (httpResponseData->pendingForceClose && !httpResponseData->inStream)) {
                /* We differ between closed and upgraded below */
                return nullptr;
            }

            /* We absolutely have to terminate parsing if shutdown unless half-open is allowed */
            if (us_socket_is_shut_down((us_socket_t *) s) && !((us_socket_t *) s)->flags.allow_half_open) {
                return nullptr;
            }

            /* Returning from a request handler without responding or attaching an onAborted handler is ill-use */
            if (!((HttpResponse<SSL> *) s)->hasResponded() && !httpResponseData->onAborted && !httpResponseData->socketData) {
                /* Throw exception here? */
                std::fprintf(stderr, "Error: Returning from a request handler without responding or attaching an abort handler is forbidden!\n");
                std::terminate();
            }

            /* If we have not responded and we have a data handler, we need to timeout to enfore client sending the data */
            if (!((HttpResponse<SSL> *) s)->hasResponded() && httpResponseData->inStream) {
                ((HttpResponse<SSL> *) s)->resetTimeout();
            }

            if (!httpResponseData->socketData && (httpResponseData->state & HttpResponseData<SSL>::HTTP_CONNECTION_CLOSE)) {
                httpResponseData->isClosing = true;
            }

            if (!httpResponseData->socketData
                && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) != 0
                && !httpResponseData->hasIncompleteMessage()
                && httpResponseData->inStream == nullptr) {
                parkedTail = true;
                return nullptr;
            }

            /* Continue parsing */
            return s;

        }, [httpResponseData, httpContextData](void *user, std::string_view data, bool fin) -> void * {


            if (httpResponseData->isConnectRequest && httpResponseData->socketData && httpContextData->onSocketData) {
                httpContextData->onSocketData(httpResponseData->socketData, SSL, (struct us_socket_t *) user, data.data(), data.length(), fin);
                if (httpContextData->upgradedWebSocket || isClosedOrUpgraded((struct us_socket_t *) user)) {
                    return nullptr;
                }
            }
            /* We always get an empty chunk even if there is no data */
            if (httpResponseData->inStream) {

                /* Todo: can this handle timeout for non-post as well? */
                if (fin) {
                    /* If we just got the last chunk (or empty chunk), disable timeout */
                    us_socket_timeout((struct us_socket_t *) user, 0);
                } else {
                    /* We still have some more data coming in later, so reset timeout */
                    /* Only reset timeout if we got enough bytes (16kb/sec) since last time we reset here */
                    httpResponseData->received_bytes_per_timeout += (unsigned int) data.length();
                    if (httpResponseData->received_bytes_per_timeout >= HTTP_RECEIVE_THROUGHPUT_BYTES * httpResponseData->idleTimeout) {
                        ((HttpResponse<SSL> *) user)->resetTimeout();
                        httpResponseData->received_bytes_per_timeout = 0;
                    }
                }

                /* We might respond in the handler, so do not change timeout after this */
                if (fin) {
                    /* If we were given the last data chunk, reset data handler to ensure following
                     * requests on the same socket won't trigger any previously registered behavior */
                    auto stream = std::move(httpResponseData->inStream);
                    httpResponseData->inStream = nullptr;
                    if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) == 0 && !httpResponseData->hasIncompleteMessage()) {
                        httpResponseData->isIdle = true;
                    }
                    stream(static_cast<HttpResponse<SSL>*>(user), data.data(), data.length(), fin, httpResponseData->userData);
                } else {
                    httpResponseData->inStream(static_cast<HttpResponse<SSL>*>(user), data.data(), data.length(), fin, httpResponseData->userData);
                }

                /* Was the socket deleted due to upgrade or closed? */
                if (httpContextData->upgradedWebSocket || isClosedOrUpgraded((struct us_socket_t *) user)) {
                    return nullptr;
                }

                /* We absolutely have to terminate parsing if shutdown unless half-open is allowed */
                if (us_socket_is_shut_down((us_socket_t *) user) && !((us_socket_t *) user)->flags.allow_half_open) {
                    return nullptr;
                }
            }
            if (fin && httpResponseData->isUpgradeRequest && httpResponseData->hasSocketDataCallback && httpResponseData->socketData && httpContextData->onSocketData) {
                httpResponseData->isConnectRequest = true;
            }
            if (httpResponseData->pendingForceClose && (fin || !httpResponseData->inStream)) {
                return nullptr;
            }
            return user;
        }, [httpContextData, httpResponseData](std::string_view name, std::string_view value) {
            if (httpResponseData->socketData && httpResponseData->inStream && httpResponseData->userData && httpContextData->onTrailer) {
                httpContextData->onTrailer(httpResponseData->userData, name.data(), name.length(), value.data(), value.length());
            }
        });

        auto httpErrorStatusCode = result.httpErrorStatusCode();

        /* Mark that we are no longer parsing Http */
        httpContextData->flags.isParsingHttp = false;
        httpContextData->parsingSocket = nullptr;
        if (!isClosedOrUpgraded((us_socket_t *) s) && httpResponseData->pendingForceClose) {
            httpResponseData->inStream = nullptr;
            httpResponseData->onWritable = nullptr;
            httpResponseData->onAborted = nullptr;
            us_socket_timeout((us_socket_t *) s, 0);
            us_socket_unref((us_socket_t *) s);
            ((AsyncSocket<SSL> *) s)->uncork();
            us_socket_close((us_socket_t *) s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
            return (us_socket_t *) s;
        }
        /* If we got fullptr that means the parser wants us to close the socket from error (same as calling the errorHandler) */
        if (httpErrorStatusCode) {
            if(httpContextData->onClientError) {
                httpContextData->onClientError(SSL, s, result.parserError, data, length);
            }
            if (!isClosedOrUpgraded((us_socket_t *) s) && !us_socket_is_shut_down((us_socket_t *) s)) {
                if (httpResponseData->socketData != nullptr
                    && ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)
                        || httpResponseData->isDrainingBeforeClose()
                        || ((AsyncSocket<SSL> *) s)->getBufferedAmount() > 0)) {
                    if (!httpContextData->onClientError) {
                        httpResponseData->state |= HttpResponseData<SSL>::HTTP_CONNECTION_CLOSE;
                    }
                } else {
                    /* The error response below bypasses the cork buffer. Responses to
                     * valid requests earlier in this read can still sit there, so send
                     * them first. */
                    ((AsyncSocket<SSL> *) s)->uncork();
                    /* For errors, we only deliver them "at most once". We don't care if they get halfways delivered or not. */
                    us_socket_write(s, httpErrorResponses[httpErrorStatusCode].data(), (int) httpErrorResponses[httpErrorStatusCode].length());
                    us_socket_shutdown(s);
                    /* Close any socket on HTTP errors */
                    us_socket_close(s, 0, nullptr);
                }
            }
        }

        auto returnedData = result.returnedData;
        if (parkedTail) {
            unsigned int consumed = result.consumedBytes();
            if (data && length > 0 && consumed < (unsigned int) length) {
                httpResponseData->parkBytes(data + consumed, (size_t) (length - (int) consumed));
                if (httpResponseData->parkedRequestBytes.size() >= LIBUS_RECV_BUFFER_LENGTH) {
                    if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) != 0
                        && (httpResponseData->state & HttpResponseData<SSL>::HTTP_END_CALLED) == 0) {
                        us_socket_unref(s);
                        ((AsyncSocket<SSL> *) s)->uncork();
                        bool isOpenCloseDelimited =
                            (httpResponseData->fromAncientRequest || httpResponseData->closeDelimited)
                            && !(httpResponseData->state & HttpResponseData<SSL>::HTTP_WROTE_CONTENT_LENGTH_HEADER)
                            && !httpResponseData->noBodyStatus;
                        if (isOpenCloseDelimited) {
                            return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, nullptr);
                        }
                        us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
                        return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_FAST_SHUTDOWN, nullptr);
                    }
                    us_socket_pause(s);
                }
            }
            us_socket_unref(s);
            auto [written, failed] = ((AsyncSocket<SSL> *) s)->uncork();
            if (written > 0 || failed) {
                ((HttpResponse<SSL> *) s)->resetTimeout();
            }
            return s;
        }
        /* We need to uncork in all cases, except for nullptr (closed socket, or upgraded socket) */
        if (returnedData != nullptr) {
            if (httpResponseData->socketData && httpContextData->onHeadersStart &&
                !httpErrorStatusCode &&
                !httpResponseData->isConnectRequest &&
                !httpResponseData->inStream &&
                (!hadIncompleteHeaders || dispatchedRequest) &&
                httpResponseData->hasIncompleteHeaders()) {
                httpContextData->onHeadersStart(httpResponseData->socketData, SSL, s);
                if (isClosedOrUpgraded(s)) {
                    us_socket_unref((us_socket_t *) returnedData);
                    return s;
                }
            }

            /* We don't want open sockets to keep the event loop alive between HTTP requests */
            us_socket_unref((us_socket_t *) returnedData);

            /* Timeout on uncork failure */
            auto [written, failed] = ((AsyncSocket<SSL> *) returnedData)->uncork();
            if (written > 0 || failed) {
                /* All Http sockets timeout by this, and this behavior match the one in HttpResponse::cork */
                ((HttpResponse<SSL> *) s)->resetTimeout();
            }

            if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) == 0 && !httpResponseData->hasIncompleteMessage() && httpResponseData->inStream == nullptr) {
                httpResponseData->isIdle = true;
            }

            /* We need to check if we should close this socket here now */
            if (httpResponseData->shouldCloseConnection()) {
                if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_CONNECTION_CLOSE)
                    || !(s->flags.allow_half_open && (httpResponseData->inStream != nullptr || httpResponseData->hasIncompleteMessage()))) {
                    if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) == 0) {
                        if (((AsyncSocket<SSL> *) s)->getBufferedAmount() == 0) {
                            ((AsyncSocket<SSL> *) s)->shutdown();
                            /* We need to force close after sending FIN since we want to hinder
                             * clients from keeping to send their huge data */
                            ((AsyncSocket<SSL> *) s)->close();
                        }
                    }
                }
            }
            return (us_socket_t *) returnedData;
        }

        /* If we upgraded, check here (differ between nullptr close and nullptr upgrade) */
        if (httpContextData->upgradedWebSocket) {
            /* This path is only for upgraded websockets */
            AsyncSocket<SSL> *asyncSocket = (AsyncSocket<SSL> *) httpContextData->upgradedWebSocket;

            /* Uncork here as well (note: what if we failed to uncork and we then pub/sub before we even upgraded?) */
            auto [written, failed] = asyncSocket->uncork();

            /* If we succeeded in uncorking, check if we have sent WebSocket FIN */
            if (!failed) {
                WebSocketData *webSocketData = (WebSocketData *) asyncSocket->getAsyncSocketData();
                if (webSocketData->isShuttingDown) {
                    /* In that case, also send TCP FIN (this is similar to what we have in ws drain handler) */
                    asyncSocket->shutdown();
                }
            }

            /* Reset upgradedWebSocket before we return */
            httpContextData->upgradedWebSocket = nullptr;
            bool skipEarlyFrames = httpContextData->upgradedWebSocketHasBody;
            httpContextData->upgradedWebSocketHasBody = false;

            /* Deliver any remaining bytes from the same packet to the upgraded WebSocket */
            unsigned int consumed = result.consumedBytes();
            if (!skipEarlyFrames && data && length > 0 && consumed < (unsigned int) length && !us_socket_is_closed((us_socket_t *) asyncSocket)) {
                struct us_socket_group_t *group = us_socket_group((us_socket_t *) asyncSocket);
                if (group && group->vtable && group->vtable->on_data) {
                    return group->vtable->on_data((us_socket_t *) asyncSocket, data + consumed, length - (int) consumed);
                }
            }

            /* Return the new upgraded websocket */
            return (us_socket_t *) asyncSocket;
        }

        /* It is okay to uncork a closed socket and we need to */
        ((AsyncSocket<SSL> *) s)->uncork();

        /* We cannot return nullptr to the underlying stack in any case */
        return s;
    }

    static us_socket_t *onWritable(us_socket_t *s) {
        auto *asyncSocket = reinterpret_cast<AsyncSocket<SSL> *>(s);
        auto *httpResponseData = reinterpret_cast<HttpResponseData<SSL> *>(asyncSocket->getAsyncSocketData());

        /* Attempt to drain the socket buffer before triggering onWritable callback */
        size_t bufferedAmount = asyncSocket->getBufferedAmount();
        if (bufferedAmount > 0) {
            /* Try to flush pending data from the socket's buffer to the network */
            size_t flushed = asyncSocket->flush();
            /* Check if there's still data waiting to be sent after flush attempt */
            if (asyncSocket->getBufferedAmount() > 0) {
                /* onEnd deferred close for these bytes; a writable event that
                 * moves nothing (EPIPE) means the peer is gone and this would
                 * otherwise spin the writable dispatch until idle timeout. */
                if (flushed == 0
                    && (httpResponseData->state & HttpResponseData<SSL>::HTTP_NODE_RECEIVED_FIN)) {
                    return asyncSocket->close();
                }
                /* Socket buffer is not completely empty yet
                * - Reset the timeout to prevent premature connection closure
                * - This allows time for another writable event or new request
                * - Return the socket to indicate we're still processing
                */
                reinterpret_cast<HttpResponse<SSL> *>(s)->resetTimeout();
                return s;
            }
            /* If bufferedAmount is now 0, we've successfully flushed everything
            * and will fall through to the next section of code
            */
        }

        auto *httpContextData = getSocketContextDataS(s);


        if ((httpResponseData->isConnectRequest || !httpResponseData->onWritable) && httpResponseData->socketData && httpContextData->onSocketDrain) {
            httpContextData->onSocketDrain(httpResponseData->socketData, SSL, (struct us_socket_t *) s);
            if (isClosedOrUpgraded(s)) {
                return s;
            }
        }
        /* Ask the developer to write data and return success (true) or failure (false), OR skip sending anything and return success (true). */
        if (httpResponseData->onWritable) {
            /* We are now writable, so hang timeout again, the user does not have to do anything so we should hang until end or tryEnd rearms timeout */
            us_socket_timeout(s, 0);

            /* We expect the developer to return whether or not write was successful (true).
             * If write was never called, the developer should still return true so that we may drain. */
            bool success = httpResponseData->callOnWritable(reinterpret_cast<HttpResponse<SSL> *>(asyncSocket), httpResponseData->offset);
            if (isClosedOrUpgraded(s)) {
                return s;
            }

            /* The developer indicated that their onWritable failed. */
            if (!success) {
                /* Skip testing if we can drain anything since that might perform an extra syscall */
                reinterpret_cast<HttpResponse<SSL> *>(s)->resetTimeout();
                return s;
            }

            /* We need to drain any remaining buffered data if success == true*/
        }

        /* Drain any socket buffer, this might empty our backpressure and thus finish the request */
        asyncSocket->flush();

        if (!httpResponseData->socketData
            && !httpResponseData->parkedRequestBytes.empty()
            && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) == 0
            && asyncSocket->getBufferedAmount() == 0
            && !us_socket_is_closed(s)
            && !us_socket_is_shut_down(s)) {
            std::string parked = std::move(httpResponseData->parkedRequestBytes);
            httpResponseData->parkedRequestBytes.clear();
            parked.reserve(parked.size() + MINIMUM_HTTP_POST_PADDING);
            us_socket_resume(s);
            return onData(s, parked.data(), (int) parked.size());
        }

        /* Should we close this connection after a response - and is this response really done? */
        if (httpResponseData->shouldCloseConnection()) {
            bool responseDone = (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING) == 0;
            if ((httpResponseData->state & HttpResponseData<SSL>::HTTP_NODE_RECEIVED_FIN)
                && httpResponseData->onWritable == nullptr
                && !httpContextData->flags.httpAllowHalfOpen) {
                responseDone = true;
            }
            if (responseDone && asyncSocket->getBufferedAmount() == 0) {
                asyncSocket->shutdown();
                /* We need to force close after sending FIN since we want to hinder
                 * clients from keeping to send their huge data */
                asyncSocket->close();
            }
        }

        /* Expect another writable event, or another request within the timeout */
        reinterpret_cast<HttpResponse<SSL> *>(s)->resetTimeout();

        return s;
    }

    static us_socket_t *onEnd(us_socket_t *s) {
        auto *asyncSocket = reinterpret_cast<AsyncSocket<SSL> *>(s);
        HttpResponseData<SSL> *httpResponseData = (HttpResponseData<SSL> *) us_socket_ext(s);
        auto *httpContextData = getSocketContextDataS(s);
        if (httpResponseData->isConnectRequest && httpResponseData->socketData && httpContextData->onSocketData) {
            httpContextData->onSocketData(httpResponseData->socketData, SSL, s, "", 0, true);
            if (isClosedOrUpgraded(s) || !us_socket_is_shut_down(s)) {
                return s;
            }
        }
        if (httpResponseData->isUntilEof()) {
            httpResponseData->clearUntilEof();
            if (httpResponseData->inStream) {
                us_socket_timeout(s, 0);
                auto inStream = std::move(httpResponseData->inStream);
                httpResponseData->inStream = nullptr;
                inStream(reinterpret_cast<HttpResponse<SSL>*>(s), "", 0, true, httpResponseData->userData);
                if (isClosedOrUpgraded(s)) {
                    return nullptr;
                }
            }
            if ((s->flags.allow_half_open || httpContextData->flags.httpAllowHalfOpen) && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)) {
                httpResponseData->state |= HttpResponseData<SSL>::HTTP_NODE_RECEIVED_FIN;
                return s;
            }
        }
        httpResponseData->state |= HttpResponseData<SSL>::HTTP_NODE_RECEIVED_FIN;
        if ((httpResponseData->hasIncompleteHeaders() || (httpResponseData->hasIncompleteMessage() && !httpResponseData->isUpgradeRequest))
            && !httpResponseData->isDrainingBeforeClose()) {
            httpResponseData->state |= HttpResponseData<SSL>::HTTP_NODE_EOF_PARSE_ERROR;
        }
        uint32_t state = httpResponseData->state;
        bool tryEndTail = (state & HttpResponseData<SSL>::HTTP_END_CALLED)
            && (state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING);
        bool doneButBuffered = !(state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)
            && asyncSocket->getBufferedAmount() > 0;
        bool pendingFlushing = (state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)
            && (httpResponseData->onWritable != nullptr || asyncSocket->getBufferedAmount() > 0);
        bool pendingHalfOpen = httpContextData->flags.httpAllowHalfOpen
            && (state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING);
        if (tryEndTail || doneButBuffered || pendingFlushing || pendingHalfOpen) {
            if (httpResponseData->socketData && httpContextData->onSocketEnd) {
                httpContextData->onSocketEnd(httpResponseData->socketData, SSL, s);
            }
            return s;
        }
        asyncSocket->uncorkWithoutSending();

        bool isOpenCloseDelimited =
            (httpResponseData->fromAncientRequest || httpResponseData->closeDelimited)
            && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)
            && !(httpResponseData->state & HttpResponseData<SSL>::HTTP_WROTE_CONTENT_LENGTH_HEADER)
            && !httpResponseData->noBodyStatus;
        if (isOpenCloseDelimited) {
            return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, nullptr);
        }

        /* We do not care for half closed sockets */
        return asyncSocket->close();
    }

    static us_socket_t *onTimeout(us_socket_t *s) {
        /* Force close rather than gracefully shutdown and risk confusing the client with a complete download */
        AsyncSocket<SSL> *asyncSocket = reinterpret_cast<AsyncSocket<SSL> *>(s);
        // Node.js by default closes the connection but they emit the timeout event before that
        HttpResponseData<SSL> *httpResponseData = reinterpret_cast<HttpResponseData<SSL> *>(asyncSocket->getAsyncSocketData());

        bool isOpenCloseDelimited =
            (httpResponseData->fromAncientRequest || httpResponseData->closeDelimited)
            && (httpResponseData->state & HttpResponseData<SSL>::HTTP_RESPONSE_PENDING)
            && !(httpResponseData->state & HttpResponseData<SSL>::HTTP_WROTE_CONTENT_LENGTH_HEADER)
            && !httpResponseData->noBodyStatus;
        if (httpResponseData->onTimeout) {
            httpResponseData->onTimeout((HttpResponse<SSL> *)s, httpResponseData->userData);
            if (isClosedOrUpgraded(s)) {
                return s;
            }
        }
        asyncSocket->uncork();
        if (isOpenCloseDelimited && !us_socket_is_closed(s)) {
            return us_socket_close(s, LIBUS_SOCKET_CLOSE_CODE_CONNECTION_RESET, nullptr);
        }
        return us_socket_close_now(s);
    }

    /* Static .rodata vtable — one per SSL value, shared by every HttpContext. */
    static inline const us_socket_vtable_t httpVTable = {
        /* on_open */         &onOpen,
        /* on_data */         &onData,
        /* on_fd */           nullptr,
        /* on_writable */     &onWritable,
        /* on_close */        &onClose,
        /* on_timeout */      &onTimeout,
        /* on_long_timeout */ nullptr,
        /* on_end */          &onEnd,
        /* on_connect_error */nullptr,
        /* on_connecting_error */ nullptr,
        /* on_handshake */    SSL ? &onHandshake : nullptr,
    };

public:
    /* Construct a new HttpContext using specified loop. SSL_CTX is built and
     * owned by TemplatedApp; we only learn about it at listen() time. */
    static HttpContext *create(Loop *loop, bool requestCert = false, bool rejectUnauthorized = false) {
        HttpContext *httpContext = new HttpContext;
        us_socket_group_init(&httpContext->group, (us_loop_t *) loop, &httpVTable, httpContext);
        if (requestCert && rejectUnauthorized) {
            httpContext->data.flags.rejectUnauthorized = true;
        }
        return httpContext;
    }

    /* Destruct the HttpContext, it does not follow RAII */
    void free() {
        us_socket_group_deinit(&group);
        delete this;
    }

    void filter(MoveOnlyFunction<void(HttpResponse<SSL> *, int)> &&filterHandler) {
        getSocketContextData()->filterHandlers.emplace_back(std::move(filterHandler));
    }

    /* Register an HTTP route handler acording to URL pattern */
    void onHttp(std::string_view method, std::string_view pattern, MoveOnlyFunction<void(HttpResponse<SSL> *, HttpRequest *)> &&handler, bool upgrade = false) {
        HttpContextData<SSL> *httpContextData = getSocketContextData();

        std::span<const std::string_view> methods;
        std::string method_buffer;
        std::string_view method_sv_buffer;
        // When it's NOT node:http, allow the uWS default precedence ordering.
        if (method == "*" && !httpContextData->flags.useStrictMethodValidation) {
            methods = detail::supportedHttpMethods;
        } else {
            method_buffer = std::string(method);
            method_sv_buffer = std::string_view(method_buffer);
            methods = {&method_sv_buffer, 1};
        }

        uint32_t priority = method == "*" ? httpContextData->currentRouter->LOW_PRIORITY : (upgrade ? httpContextData->currentRouter->HIGH_PRIORITY : httpContextData->currentRouter->MEDIUM_PRIORITY);

        /* If we are passed nullptr then remove this */
        if (!handler) {
            for (const auto &method : methods) {
                httpContextData->currentRouter->remove(method, pattern, priority);
            }
            return;
        }

        /* Record this route's parameter offsets */
        std::map<std::string, unsigned short, std::less<>> parameterOffsets;
        unsigned short offset = 0;
        for (unsigned int i = 0; i < pattern.length(); i++) {
            if (pattern[i] == ':') {
                i++;
                unsigned int start = i;
                while (i < pattern.length() && pattern[i] != '/') {
                    i++;
                }
                parameterOffsets[std::string(pattern.data() + start, i - start)] = offset;
                offset++;
            }
        }



        httpContextData->currentRouter->add(methods, pattern, [handler = std::move(handler), parameterOffsets = std::move(parameterOffsets), httpContextData](auto *r) mutable {
            auto user = r->getUserData();
            user.httpRequest->setYield(false);
            user.httpRequest->setParameters(r->getParameters());
            user.httpRequest->setParameterOffsets(&parameterOffsets);

            if (!httpContextData->flags.usingCustomExpectHandler) {
                /* Middleware? Automatically respond to expectations */
                std::string_view expect = user.httpRequest->getHeader("expect");
                if (expect.length() && expect == "100-continue") {
                    user.httpResponse->writeContinue();
                }
            }

            handler(user.httpResponse, user.httpRequest);

            /* If any handler yielded, the router will keep looking for a suitable handler. */
            if (user.httpRequest->getYield()) {
                return false;
            }
            return true;
        }, priority);
    }

    /* Listen to port using this HttpContext. ssl_ctx may be nullptr for plain HTTP. */
    us_listen_socket_t *listen(struct ssl_ctx_st *sslCtx, const char *host, int port, int options) {
        int error = 0;
        /* HTTP clients always send first (the request, or ClientHello for TLS), so defer
         * accept() until data arrives and dispatch the read immediately after accept. */
        auto socket = us_socket_group_listen(&group, socketKind(), sslCtx, host, port, options | LIBUS_LISTEN_DEFER_ACCEPT, sizeof(HttpResponseData<SSL>), &error);
        // we dont depend on libuv ref for keeping it alive
        if (socket) {
          us_socket_unref(&socket->s);
        }
        return socket;
    }

    /* Listen to unix domain socket using this HttpContext */
    us_listen_socket_t *listen_unix(struct ssl_ctx_st *sslCtx, const char *path, size_t pathlen, int options) {
        int error = 0;
        auto* socket = us_socket_group_listen_unix(&group, socketKind(), sslCtx, path, pathlen, options, sizeof(HttpResponseData<SSL>), &error);
        // we dont depend on libuv ref for keeping it alive
        if (socket) {
            us_socket_unref(&socket->s);
        }

        return socket;
    }
};

}
