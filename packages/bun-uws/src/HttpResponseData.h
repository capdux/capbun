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
// clang-format off
#pragma once

/* This data belongs to the HttpResponse */

#include "HttpParser.h"
#include "AsyncSocketData.h"
#include "ProxyParser.h"
#include "HttpContext.h"

#include "MoveOnlyFunction.h"

namespace uWS {

template <bool SSL>
struct HttpContext;

template <bool SSL>
struct HttpResponseData : AsyncSocketData<SSL>, HttpParser {
    template <bool> friend struct HttpResponse;
    template <bool> friend struct HttpContext;
    public:
    using OnWritableCallback = bool (*)(uWS::HttpResponse<SSL>*, uint64_t, void*);
    using OnAbortedCallback = void (*)(uWS::HttpResponse<SSL>*, void*);
    using OnTimeoutCallback = void (*)(uWS::HttpResponse<SSL>*, void*);
    using OnDataCallback = void (*)(uWS::HttpResponse<SSL>* response, const char* chunk, size_t chunk_length, bool, void*);

    /* When we are done with a response we mark it like so */
    void markDone(uWS::HttpResponse<SSL> *uwsRes) {
        onAborted = nullptr;
        /* Also remove onWritable so that we do not emit when draining behind the scenes. */
        onWritable = nullptr;
        /* Ignore data after this point */
        if (!socketData) {
            inStream = nullptr;
        }

        // Ensure we don't call a timeout callback
        onTimeout = nullptr;

        /* We are done with this request */
        this->state &= ~HttpResponseData<SSL>::HTTP_RESPONSE_PENDING;

        HttpResponseData<SSL> *httpResponseData = uwsRes->getHttpResponseData();
        if (!this->hasIncompleteMessage() && this->inStream == nullptr && this->parkedRequestBytes.empty()) {
            httpResponseData->isIdle = true;
        }
        if (!this->parkedRequestBytes.empty() && !us_socket_is_closed((us_socket_t *) uwsRes)) {
            us_poll_change(&((us_socket_t *) uwsRes)->p, ((us_socket_t *) uwsRes)->group->loop,
                us_poll_events(&((us_socket_t *) uwsRes)->p) | LIBUS_SOCKET_WRITABLE);
        }
    }

    /* Caller of onWritable. It is possible onWritable calls markDone so we need to borrow it. */
    bool callOnWritable(uWS::HttpResponse<SSL>* response, uint64_t offset) {
        /* Borrow real onWritable */
        auto* borrowedOnWritable = std::move(onWritable);

        /* Set onWritable to placeholder */
        onWritable = [](uWS::HttpResponse<SSL>*, uint64_t, void*) {return true;};

        /* Run borrowed onWritable */
        bool ret = borrowedOnWritable(response, offset, writableUserData);

        /* If we still have onWritable (the placeholder) then move back the real one */
        if (onWritable) {
            /* We haven't reset onWritable, so give it back */
            onWritable = std::move(borrowedOnWritable);
        }

        return ret;
    }
    /* Bits of status */
    enum  : uint32_t {
        HTTP_STATUS_CALLED = 1, // used
        HTTP_WRITE_CALLED = 2, // used
        HTTP_END_CALLED = 4, // used
        HTTP_RESPONSE_PENDING = 8, // used
        HTTP_CONNECTION_CLOSE = 16, // used
        HTTP_WROTE_CONTENT_LENGTH_HEADER = 32, // used
        HTTP_WROTE_DATE_HEADER = 64, // used
        HTTP_WROTE_TRANSFER_ENCODING_HEADER = 128, // used
        HTTP_NODE_RECEIVED_FIN = 1 << 15,
        HTTP_CLOSE_WHEN_IDLE = 1 << 17,
        HTTP_SEND_WHEN_COMPLETE = 1 << 18,
        HTTP_NODE_EOF_PARSE_ERROR = 1 << 19,
        HTTP_CONNECTION_SCOPED = HTTP_NODE_RECEIVED_FIN | HTTP_CLOSE_WHEN_IDLE,
    };

    bool shouldCloseConnection() const {
        return (state & (HTTP_CONNECTION_CLOSE | HTTP_NODE_RECEIVED_FIN)) != 0
            || ((state & HTTP_CLOSE_WHEN_IDLE) && this->isIdle);
    }

    /* The response that closes this connection (Connection: close, HTTP/1.0, a
     * close-delimited body) is complete; the socket only stays open until its
     * buffered bytes drain. Nothing received from here on is a request this
     * connection may answer (RFC 9112 9.6). */
    bool isDrainingBeforeClose() const {
        return (state & (HTTP_CONNECTION_CLOSE | HTTP_RESPONSE_PENDING)) == HTTP_CONNECTION_CLOSE;
    }

    /* Shared context pointer */
    void* userData = nullptr;
    void* writableUserData = nullptr;
    void* socketData = nullptr;

    /* Per socket event handlers */
    OnWritableCallback onWritable = nullptr;
    OnAbortedCallback onAborted = nullptr;
    OnDataCallback inStream = nullptr;
    OnTimeoutCallback onTimeout = nullptr;
    /* Outgoing offset */
    uint64_t offset = 0;

    /* Bytes received after an HTTP request that is still pending (e.g., WebSocket
     * early frames arriving before an async server.upgrade(req), or pipelined bytes). */
    std::string parkedRequestBytes;

    void parkBytes(const char *data, size_t length) {
        if (data && length > 0) {
            parkedRequestBytes.append(data, length);
        }
    }

    /* Let's track number of bytes since last timeout reset in data handler */
    unsigned int received_bytes_per_timeout = 0;

    /* Current state (content-length sent, status sent, write called, etc */
    uint32_t state = 0;
    uint8_t idleTimeout = 10; // default HTTP_TIMEOUT 10 seconds
    bool fromAncientRequest = false;
    bool closeDelimited = false;
    bool explicitChunked = false;
    bool isConnectRequest = false;
    bool isUpgradeRequest = false;
    bool hasSocketDataCallback = false;
    /* When set, the response carries no body framing at all: no Content-Length,
     * no chunked encoding, no terminating chunk. writeStatus() sets it for 1xx
     * and 204 (RFC 9110 8.6); node:http additionally sets it for 304. */
    bool noBodyStatus = false;
    bool wroteConnectionHeader = false;
    bool sawConnectionClose = false;
    bool pendingForceClose = false;
    unsigned char h2PrefaceMatched = 0;

#ifdef UWS_WITH_PROXY
    ProxyParser proxyParser;
#endif
};

}
