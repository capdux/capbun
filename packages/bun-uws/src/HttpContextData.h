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

#ifndef UWS_HTTPCONTEXTDATA_H
#define UWS_HTTPCONTEXTDATA_H

#include "HttpRouter.h"

#include <vector>
#include "MoveOnlyFunction.h"
#include "HttpParser.h"
namespace uWS {
template<bool> struct HttpResponse;
struct HttpRequest;
struct Http2Context;

struct HttpFlags {
    bool isParsingHttp: 1 = false;
    bool rejectUnauthorized: 1 = false;
    bool usingCustomExpectHandler: 1 = false;
    bool requireHostHeader: 1 = true;
    bool isAuthorized: 1 = false;
    bool useStrictMethodValidation: 1 = false;
    bool lenientHeaders: 1 = false;
    bool lenientTransferEncoding: 1 = false;
    bool isNodeHTTPServer: 1 = false;
    bool httpAllowHalfOpen: 1 = false;
};

template <bool SSL>
struct alignas(16) HttpContextData {
    template <bool> friend struct HttpContext;
    template <bool> friend struct HttpResponse;
    template <bool> friend struct TemplatedApp;
    friend struct Http2Context;
private:
    std::vector<MoveOnlyFunction<void(HttpResponse<SSL> *, int)>> filterHandlers;
    using OnSocketDataCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket, const char *data, int length, bool last);
    using OnSocketDrainCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket);
    using OnSocketUpgradedCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket);
    using OnHeadersStartCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket);
    using OnTrailerCallback = void (*)(void *userData, const char *name, size_t nameLength, const char *value, size_t valueLength);
    using OnClientErrorCallback = MoveOnlyFunction<void(int is_ssl, struct us_socket_t *rawSocket, uWS::HttpParserError errorCode, char *rawPacket, int rawPacketLength)>;
    using OnTlsClientErrorCallback = MoveOnlyFunction<void(struct us_socket_t *rawSocket, const char *code, const char *message)>;
    using OnSocketClosedCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket, int closeReason);
    using OnSocketEndCallback = void (*)(void* userData, int is_ssl, struct us_socket_t *rawSocket);

    MoveOnlyFunction<void(const char *hostname)> missingServerNameHandler;

    struct RouterData {
        HttpResponse<SSL> *httpResponse;
        HttpRequest *httpRequest;
    };

    /* This is the currently browsed-to router when using SNI */
    HttpRouter<RouterData> *currentRouter = &router;

    /* This is the default router for default SNI or non-SSL */
    HttpRouter<RouterData> router;
    void *upgradedWebSocket = nullptr;
    bool upgradedWebSocketHasBody = false;
    void *parsingSocket = nullptr;
    /* Used to simulate Node.js socket events. */
    OnSocketClosedCallback onSocketClosed = nullptr;
    OnSocketEndCallback onSocketEnd = nullptr;
    OnSocketDrainCallback onSocketDrain = nullptr;
    OnSocketDataCallback onSocketData = nullptr;
    OnSocketUpgradedCallback onSocketUpgraded = nullptr;
    OnHeadersStartCallback onHeadersStart = nullptr;
    OnTrailerCallback onTrailer = nullptr;
    OnClientErrorCallback onClientError = nullptr;
    OnTlsClientErrorCallback onTlsClientError = nullptr;

    uint64_t maxHeaderSize = 0; // 0 means no limit
    uint64_t maxHeadersCount = 0; // 0 means no limit (bounded by UWS_HTTP_MAX_HEADERS_COUNT)
    uint64_t maxRequestBodySize = UINT64_MAX;
    Http2Context *http2Context = nullptr;
    us_socket_t *(*onHttp2)(void *http2Context, us_socket_t *s, char *data, int length, unsigned prefaceConsumed) = nullptr;
    bool allowHttp1 = true;

    // TODO: SNI
    void clearRoutes() {
        this->router = HttpRouter<RouterData>{};
        this->currentRouter = &router;
        /* Not filterHandlers: filters are per-context open/close hooks, not
         * routes. server.reload() never re-registers them, so wiping them here
         * leaves Bun's active_connection_count (and node:http's 'connection'
         * event) decoupled for the rest of the server's life. */
    }

public:
    
    HttpFlags flags;
};

}

#endif // UWS_HTTPCONTEXTDATA_H
