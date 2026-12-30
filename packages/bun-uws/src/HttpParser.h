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

#ifndef UWS_HTTP_MAX_HEADERS_COUNT
#define UWS_HTTP_MAX_HEADERS_COUNT 200
#endif

// todo: HttpParser is in need of a few clean-ups and refactorings

/* The HTTP parser is an independent module subject to unit testing / fuzz testing */

#include <string>
#include <cstring>
#include <algorithm>
#include <climits>
#include <limits>
#include <string_view>
#include <span>
#include <map>
#include "MoveOnlyFunction.h"
#include "ChunkedEncoding.h"

#include "BloomFilter.h"
#include "ProxyParser.h"
#include "QueryParser.h"
#include "HttpErrors.h"

#if defined(_WIN32)
#define strncasecmp _strnicmp
#endif

extern "C" size_t BUN_DEFAULT_MAX_HTTP_HEADER_SIZE;
extern "C" int16_t Bun__HTTPMethod__from(const char *str, size_t len);

namespace uWS
{

    /* We require at least this much post padding */
    static const unsigned int MINIMUM_HTTP_POST_PADDING = 32;

    enum HttpParserError: uint8_t {
        HTTP_PARSER_ERROR_NONE = 0,
        HTTP_PARSER_ERROR_INVALID_CHUNKED_ENCODING = 1,
        HTTP_PARSER_ERROR_INVALID_CONTENT_LENGTH = 2,
        HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING = 3,
        HTTP_PARSER_ERROR_MISSING_HOST_HEADER = 4,
        HTTP_PARSER_ERROR_INVALID_REQUEST = 5,
        HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE = 6,
        HTTP_PARSER_ERROR_INVALID_HTTP_VERSION = 7,
        HTTP_PARSER_ERROR_INVALID_EOF = 8,
        HTTP_PARSER_ERROR_INVALID_METHOD = 9,
        HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN = 10,
        HTTP_PARSER_ERROR_TRAILER_CONTENT_LENGTH = 11,
        HTTP_PARSER_ERROR_INVALID_URL = 12,
        HTTP_PARSER_ERROR_STRICT = 13,
        HTTP_PARSER_ERROR_LF_EXPECTED = 14,
        HTTP_PARSER_ERROR_EMPTY_CONTENT_LENGTH = 15,
        HTTP_PARSER_ERROR_CONTENT_LENGTH_INVALID_CHAR = 16,
        HTTP_PARSER_ERROR_CONTENT_LENGTH_OVERFLOW = 17,
        HTTP_PARSER_ERROR_DUPLICATE_CONTENT_LENGTH = 18,
    };


    enum HTTPHeaderParserError: uint8_t {
        HTTP_HEADER_PARSER_ERROR_NONE = 0,
        HTTP_HEADER_PARSER_ERROR_INVALID_HTTP_VERSION = 1,
        HTTP_HEADER_PARSER_ERROR_INVALID_REQUEST = 2,
        HTTP_HEADER_PARSER_ERROR_INVALID_METHOD = 3,
        HTTP_HEADER_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE = 4,
        HTTP_HEADER_PARSER_ERROR_INVALID_URL = 5,
    };

    struct HttpParserResult {
        HttpParserError parserError = HTTP_PARSER_ERROR_NONE;
        unsigned int errorStatusCodeOrConsumedBytes = 0;
        void* returnedData = nullptr;
    public:
        static HttpParserResult error(unsigned int errorStatusCode, HttpParserError error) {
            return HttpParserResult{.parserError = error, .errorStatusCodeOrConsumedBytes = errorStatusCode, .returnedData = nullptr};
        }

        static HttpParserResult success(unsigned int consumedBytes, void* data = nullptr) {
            return HttpParserResult{.parserError = HTTP_PARSER_ERROR_NONE, .errorStatusCodeOrConsumedBytes = consumedBytes, .returnedData = data};
        }

        static HttpParserResult shortRead() {
            return HttpParserResult{.parserError = HTTP_PARSER_ERROR_NONE, .errorStatusCodeOrConsumedBytes = 0, .returnedData = nullptr};
        }

        /* Returns the number of consumed bytes if there was no error, otherwise 0 */
        unsigned int consumedBytes() {
            if (parserError != HTTP_PARSER_ERROR_NONE) {
                return 0;
            }
            return errorStatusCodeOrConsumedBytes;
        }

        /* Returns the HTTP error status code if there was an error, otherwise 0 */
        unsigned int httpErrorStatusCode() {
            if (parserError != HTTP_PARSER_ERROR_NONE) {
                return errorStatusCodeOrConsumedBytes;
            }
            return 0;
        }

        bool isShortRead() {
            return parserError == HTTP_PARSER_ERROR_NONE && errorStatusCodeOrConsumedBytes == 0;
        }


        /* Returns true if there was an error */
        bool isError() {
            return parserError != HTTP_PARSER_ERROR_NONE;
        }
    };

    struct ConsumeRequestLineResult {
        char *position;
        bool isAncientHTTP;
        bool isConnect;
        HTTPHeaderParserError headerParserError;
        public:
        static ConsumeRequestLineResult error(HTTPHeaderParserError error) {
            return ConsumeRequestLineResult{nullptr, false, false, error};
        }

        static ConsumeRequestLineResult success(char *position, bool isAncientHTTP = false, bool isConnect = false) {
            return ConsumeRequestLineResult{position, isAncientHTTP, isConnect, HTTP_HEADER_PARSER_ERROR_NONE};
        }

        static ConsumeRequestLineResult shortRead(bool isAncientHTTP = false, bool isConnect = false) {
            return ConsumeRequestLineResult{nullptr, isAncientHTTP, isConnect, HTTP_HEADER_PARSER_ERROR_NONE};
        }

        bool isErrorOrShortRead() {
            return headerParserError != HTTP_HEADER_PARSER_ERROR_NONE || position == nullptr;
        }
    };

    struct HttpRequest
    {

        friend struct HttpParser;

    private:
        struct Header
        {
            std::string_view key, value;
        } headers[UWS_HTTP_MAX_HEADERS_COUNT];
        bool ancientHttp;
        bool didYield = false;
        unsigned int querySeparator;
        BloomFilter bf;
        std::pair<int, std::string_view *> currentParameters;
        std::map<std::string, unsigned short, std::less<>> *currentParameterOffsets = nullptr;

    public:
        /* Any data pipelined after the HTTP headers (before response).
         * Used for Node.js compatibility: 'connect' and 'upgrade' events
         * pass this as the 'head' Buffer parameter.
         * WARNING: This points to data in the receive buffer and may be stack-allocated.
         * Must be cloned before the request handler returns. */
        std::span<const char> head;

        bool isAncient()
        {
            return ancientHttp;
        }

        bool getYield()
        {
            return didYield;
        }

        /* Iteration over headers (key, value) */
        struct HeaderIterator
        {
            Header *ptr;

            bool operator!=(const HeaderIterator &other) const
            {
                /* Comparison with end is a special case */
                if (ptr != other.ptr)
                {
                    return other.ptr || ptr->key.length();
                }
                return false;
            }

            HeaderIterator &operator++()
            {
                ptr++;
                return *this;
            }

            std::pair<std::string_view, std::string_view> operator*() const
            {
                return {ptr->key, ptr->value};
            }
        };

        HeaderIterator begin()
        {
            return {headers + 1};
        }

        HeaderIterator end()
        {
            return {nullptr};
        }

        /* If you do not want to handle this route */
        void setYield(bool yield)
        {
            didYield = yield;
        }

        static inline bool equalsLowercase(std::string_view raw, std::string_view lower)
        {
            if (raw.length() != lower.length()) {
                return false;
            }
            const char *a = raw.data();
            const char *b = lower.data();
            for (size_t i = 0; i < raw.length(); i++) {
                unsigned char ca = static_cast<unsigned char>(a[i]);
                if (ca >= 'A' && ca <= 'Z') {
                    ca |= 32;
                }
                if (ca != static_cast<unsigned char>(b[i])) {
                    return false;
                }
            }
            return true;
        }

        std::string_view getHeader(std::string_view lowerCasedHeader)
        {
            if (bf.mightHave(lowerCasedHeader))
            {
                for (Header *h = headers; (++h)->key.length();)
                {
                    if (equalsLowercase(h->key, lowerCasedHeader))
                    {
                        return h->value;
                    }
                }
            }
            return std::string_view(nullptr, 0);
        }

        void clearHeaderValue(std::string_view lowerCasedHeader)
        {
            if (bf.mightHave(lowerCasedHeader))
            {
                for (Header *h = headers; (++h)->key.length();)
                {
                    if (equalsLowercase(h->key, lowerCasedHeader))
                    {
                        h->value = std::string_view(h->value.data(), 0);
                    }
                }
            }
        }

        struct TransferEncoding {
            bool has: 1 = false;
            bool chunked: 1 = false;
            bool invalid: 1 = false;
            bool chunkedNotLast: 1 = false;
            bool hasHeader: 1 = false;
            bool hasNonChunked: 1 = false;
            bool trailingEmpty: 1 = false;
        };

        TransferEncoding getTransferEncoding()
        {
            TransferEncoding te;

            if (!bf.mightHave("transfer-encoding")) {
                return te;
            }

            bool sawChunked = false;
            for (Header *h = headers; (++h)->key.length();) {
                if (equalsLowercase(h->key, "transfer-encoding")) {
                    te.hasHeader = true;

                    // Parse comma-separated values, ensuring "chunked" is last if present
                    const auto value = h->value;
                    size_t pos = 0;
                    size_t lastTokenLen = 0;
                    bool trailingEmpty = false;

                    while (pos < value.length()) {
                        // Skip leading whitespace
                        while (pos < value.length() && (value[pos] == ' ' || value[pos] == '\t')) {
                            pos++;
                        }

                        // Remember start of this token
                        size_t tokenStart = pos;

                        // Find end of token (until comma or end)
                        while (pos < value.length() && value[pos] != ',') {
                            pos++;
                        }

                        // Trim trailing whitespace from token
                        size_t tokenEnd = pos;
                        while (tokenEnd > tokenStart && (value[tokenEnd - 1] == ' ' || value[tokenEnd - 1] == '\t')) {
                            tokenEnd--;
                        }

                        size_t tokenLen = tokenEnd - tokenStart;
                        if (tokenLen > 0) {
                            trailingEmpty = false;
                            if (sawChunked) [[unlikely]] {
                                te.invalid = true;
                                te.chunkedNotLast = true;
                            }
                            if (tokenLen == 7 && strncasecmp(value.data() + tokenStart, "chunked", 7) == 0) [[likely]] {
                                sawChunked = true;
                                te.chunked = true;
                            } else {
                                te.hasNonChunked = true;
                                te.chunked = false;
                            }
                            lastTokenLen = tokenLen;
                        } else if (pos < value.length() && value[pos] == ',') {
                            trailingEmpty = true;
                            te.chunked = false;
                        } else if (lastTokenLen > 0) {
                            trailingEmpty = true;
                            te.chunked = false;
                        }

                        // Move past comma if present
                        if (pos < value.length() && value[pos] == ',') {
                            trailingEmpty = true;
                            te.chunked = false;
                            if (sawChunked) {
                                te.chunkedNotLast = true;
                            }
                            pos++;
                        }
                    }

                    if (trailingEmpty) {
                        te.trailingEmpty = true;
                    }

                    if (lastTokenLen == 0) {
                        for (size_t i = 0; i < value.length(); i++) {
                            if (value[i] != ' ' && value[i] != '\t') {
                                te.invalid = true;
                                break;
                            }
                        }
                    }

                    if (lastTokenLen > 0) {
                        te.has = true;
                    }
                }
            }

            return te;
        }

        bool isUpgradeRequest()
        {
            if (!bf.mightHave("upgrade")) {
                return false;
            }
            bool hasUpgradeHeader = false;
            for (Header *h = headers; (++h)->key.length();) {
                if (equalsLowercase(h->key, "upgrade")) {
                    const auto v = h->value;
                    size_t start = 0;
                    size_t end = v.length();
                    while (start < end && (v[start] == ' ' || v[start] == '\t')) start++;
                    while (end > start && (v[end - 1] == ' ' || v[end - 1] == '\t')) end--;
                    if (end > start) {
                        hasUpgradeHeader = true;
                        break;
                    }
                }
            }
            if (!hasUpgradeHeader) {
                return false;
            }
            if (!bf.mightHave("connection") && !bf.mightHave("proxy-connection")) {
                return false;
            }
            for (Header *h = headers; (++h)->key.length();) {
                if (equalsLowercase(h->key, "connection") ||
                    equalsLowercase(h->key, "proxy-connection")) {
                    const auto v = h->value;
                    size_t pos = 0;
                    while (pos < v.length()) {
                        while (pos < v.length() && (v[pos] == ' ' || v[pos] == '\t')) pos++;
                        size_t tokenStart = pos;
                        bool hitControl = false;
                        while (pos < v.length() && v[pos] != ',') {
                            unsigned char c = (unsigned char)v[pos];
                            if ((c < 0x20 && c != '\t') || c == 0x7f) {
                                hitControl = true;
                                break;
                            }
                            pos++;
                        }
                        size_t tokenEnd = pos;
                        while (tokenEnd > tokenStart && (v[tokenEnd - 1] == ' ' || v[tokenEnd - 1] == '\t')) tokenEnd--;
                        if (!hitControl && (tokenEnd - tokenStart) == 7 && strncasecmp(v.data() + tokenStart, "upgrade", 7) == 0) {
                            return true;
                        }
                        if (hitControl) {
                            break;
                        }
                        if (pos < v.length() && v[pos] == ',') pos++;
                    }
                }
            }
            return false;
        }

        bool hasConnectionClose(bool checkProxyConnectionHeader = false)
        {
            const bool checkConnection = bf.mightHave("connection");
            const bool checkProxyConnection = checkProxyConnectionHeader && bf.mightHave("proxy-connection");
            if (!checkConnection && !checkProxyConnection) {
                return false;
            }
            for (Header *h = headers; (++h)->key.length();) {
                if ((checkConnection && equalsLowercase(h->key, "connection")) ||
                    (checkProxyConnection && equalsLowercase(h->key, "proxy-connection"))) {
                    const auto v = h->value;
                    size_t pos = 0;
                    while (pos < v.length()) {
                        while (pos < v.length() && (v[pos] == ' ' || v[pos] == '\t')) pos++;
                        size_t tokenStart = pos;
                        bool hitControl = false;
                        while (pos < v.length() && v[pos] != ',') {
                            unsigned char c = (unsigned char)v[pos];
                            if ((c < 0x20 && c != '\t') || c == 0x7f) {
                                hitControl = true;
                                break;
                            }
                            pos++;
                        }
                        size_t tokenEnd = pos;
                        while (tokenEnd > tokenStart && (v[tokenEnd - 1] == ' ' || v[tokenEnd - 1] == '\t')) tokenEnd--;
                        if (!hitControl && (tokenEnd - tokenStart) == 5 && strncasecmp(v.data() + tokenStart, "close", 5) == 0) {
                            return true;
                        }
                        if (hitControl) {
                            break;
                        }
                        if (pos < v.length() && v[pos] == ',') pos++;
                    }
                }
            }
            return false;
        }


        std::string_view getUrl()
        {
            return std::string_view(headers->value.data(), querySeparator);
        }

        std::string_view getFullUrl()
        {
            return headers->value;
        }

        /* Hack: this should be getMethod */
        std::string_view getCaseSensitiveMethod()
        {
            return headers->key;
        }

        std::string_view getMethod()
        {
            /* Compatibility hack: lower case method (todo: remove when major version bumps) */
            for (unsigned int i = 0; i < headers->key.length(); i++)
            {
                ((char *)headers->key.data())[i] |= 32;
            }

            return headers->key;
        }

        /* Returns the raw querystring as a whole, still encoded */
        std::string_view getQuery()
        {
            if (querySeparator < headers->value.length())
            {
                /* Strip the initial ? */
                return headers->value.substr(querySeparator + 1);
            }
            else
            {
                return std::string_view(nullptr, 0);
            }
        }

        /* Finds and decodes the URI component. */
        std::string_view getQuery(std::string_view key)
        {
            /* Raw querystring including initial '?' sign */
            return getDecodedQueryValue(key, headers->value.substr(querySeparator));
        }

        void setParameters(std::pair<int, std::string_view *> parameters)
        {
            currentParameters = parameters;
        }

        void setParameterOffsets(std::map<std::string, unsigned short, std::less<>> *offsets)
        {
            currentParameterOffsets = offsets;
        }

        std::string_view getParameter(std::string_view name) {
            if (!currentParameterOffsets) {
                return {nullptr, 0};
            }
            auto it = currentParameterOffsets->find(name);
            if (it == currentParameterOffsets->end()) {
                return {nullptr, 0};
            }
            return getParameter(it->second);
        }

        std::string_view getParameter(unsigned short index) {
            if (currentParameters.first < (int)index) {
                return {};
            } else {
                return currentParameters.second[index];
            }
        }
    };

    struct HttpParser
    {

    private:
        std::string fallback;
         /* This guy really has only 30 bits since we reserve two highest bits to chunked encoding parsing state */
        uint64_t remainingStreamingBytes = 0;
        uint16_t chunkExtensionBytes = 0;
        uint32_t trailerCount = 0;
        size_t trailerBytes = 0;

        const size_t MAX_FALLBACK_SIZE = BUN_DEFAULT_MAX_HTTP_HEADER_SIZE;

    protected:
        bool isClosing = false;

    private:

        /* Returns UINT64_MAX on error. Maximum 999999999 is allowed. */
        static uint64_t toUnsignedInteger(std::string_view str) {
            /* We assume at least 64-bit integer giving us safely 999999999999999999 (18 number of 9s) */
            if (str.length() > 18) {
                return UINT64_MAX;
            }

            uint64_t unsignedIntegerValue = 0;
            for (char c : str) {
                /* As long as the letter is 0-9 we cannot overflow. */
                if (c < '0' || c > '9') {
                    return UINT64_MAX;
                }
                unsignedIntegerValue = unsignedIntegerValue * 10ull + ((unsigned int) c - (unsigned int) '0');
            }
            return unsignedIntegerValue;
        }

        static inline uint64_t hasLess(uint64_t x, uint64_t n) {
            return (((x)-~0ULL/255*(n))&~(x)&~0ULL/255*128);
        }

        static inline uint64_t hasMore(uint64_t x, uint64_t n) {
            return (( ((x)+~0ULL/255*(127-(n))) |(x))&~0ULL/255*128);
        }

        static inline uint64_t hasBetween(uint64_t x, uint64_t m, uint64_t n) {
            return (( (~0ULL/255*(127+(n))-((x)&~0ULL/255*127)) &~(x)& (((x)&~0ULL/255*127)+~0ULL/255*(127-(m))) )&~0ULL/255*128);
        }

        static inline bool notFieldNameWord(uint64_t x) {
            return hasLess(x, '-') |
            hasBetween(x, '-', '0') |
            hasBetween(x, '9', 'A') |
            hasBetween(x, 'Z', 'a') |
            hasMore(x, 'z');
        }

        /* RFC 9110 5.6.2. Tokens */
        /* Hyphen is not checked here as it is very common */
        static inline bool isUnlikelyFieldNameByte(unsigned char c)
        {
            /* Digits and 14 of the 15 non-alphanum characters (lacking hyphen) */
            return ((c == '~') | (c == '|') | (c == '`') | (c == '_') | (c == '^') | (c == '.') | (c == '+')
                | (c == '*') | (c == '!')) || ((c >= 48) & (c <= 57)) || ((c <= 39) & (c >= 35));
        }

        static inline bool isFieldNameByte(unsigned char in) {
            /* Most common is lowercase alpha and hyphen */
            if (((in >= 97) & (in <= 122)) | (in == '-')) [[likely]] {
                return true;
            /* Second is upper case alpha */
            } else if ((in >= 65) & (in <= 90)) [[unlikely]] {
                return true;
            /* These are rarely used but still valid */
            } else if (isUnlikelyFieldNameByte(in)) [[unlikely]] {
                return true;
            }
            return false;
        }

        static inline char *consumeFieldName(char *p) {
            /* Best case fast path (particularly useful with clang) */
            while (true) {
                while ((*p >= 65) & (*p <= 90)) [[likely]] {
                    p++;
                }
                while (((*p >= 97) & (*p <= 122))) [[likely]] {
                    p++;
                }
                if (*p == ':') {
                    return p;
                }
                if (*p == '-') {
                    p++;
                } else if (!((*p >= 65) & (*p <= 90))) {
                    /* Exit fast path parsing */
                    break;
                }
            }

            /* Generic */
            while (isFieldNameByte(*(unsigned char *)p)) {
                p++;
            }
            return p;
        }

        static bool isValidMethod(std::string_view str, bool useStrictMethodValidation) {
            if (str.empty()) return false;

            if (useStrictMethodValidation) {
                return Bun__HTTPMethod__from(str.data(), str.length()) != -1;
            }

            for (char c : str) {
                if (!isValidMethodChar(c))
                    return false;
            }
            return true;
        }

        static inline bool isValidMethodChar(char c) {
            return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) || c == '-';
        }

        /* RFC 9110 Section 5.5: optional whitespace (OWS) is SP or HTAB */
        static inline bool isHTTPHeaderValueWhitespace(unsigned char c) {
            return c == ' ' || c == '\t';
        }

        static inline int isHTTPorHTTPSPrefixForProxies(char *data, char *end) {
            // We can check 8 because:
            // 1. If it's "http://" that's 7 bytes, and it's supposed to at least have a trailing slash.
            // 2. If it's "https://" that's 8 bytes exactly.
            if (data + 8 >= end) [[unlikely]] {
                // if it's not at least 8 bytes, let's try again later
                return -1;
            }

            uint64_t http;
            __builtin_memcpy(&http, data, sizeof(uint64_t));

            uint32_t first_four_bytes = http & static_cast<uint32_t>(0xFFFFFFFF);
            // check if any of the first four bytes are > non-ascii
            if ((first_four_bytes & 0x80808080) != 0) [[unlikely]] {
                return 0;
            }
            first_four_bytes |= 0x20202020; // Lowercase the first four bytes

            static constexpr char http_lowercase_bytes[4] = {'h', 't', 't', 'p'};
            static constexpr uint32_t http_lowercase_bytes_int = __builtin_bit_cast(uint32_t, http_lowercase_bytes);
            if (first_four_bytes == http_lowercase_bytes_int) [[likely]] {
                if (__builtin_memcmp(reinterpret_cast<char *>(&http) + 4, "://", 3) == 0) [[likely]] {
                    return 1;
                }

                static constexpr char s_colon_slash_slash[4] = {'s', ':', '/', '/'};
                static constexpr uint32_t s_colon_slash_slash_int = __builtin_bit_cast(uint32_t, s_colon_slash_slash);

                static constexpr char S_colon_slash_slash[4] = {'S', ':', '/', '/'};
                static constexpr uint32_t S_colon_slash_slash_int = __builtin_bit_cast(uint32_t, S_colon_slash_slash);

                // Extract the last four bytes from the uint64_t
                const uint32_t last_four_bytes = (http >> 32) & static_cast<uint32_t>(0xFFFFFFFF);
                return (last_four_bytes == s_colon_slash_slash_int) || (last_four_bytes == S_colon_slash_slash_int);
            }

            return 0;
        }


        /* Puts method as key, target as value and returns non-null (or nullptr on error). */
        static inline ConsumeRequestLineResult consumeRequestLine(char *data, char *end, HttpRequest::Header &header, bool useStrictMethodValidation, uint64_t maxHeaderSize) {
            /* Scan until single SP, assume next is / (origin request) */
            char *start = data;
            /* This catches the post padded CR and fails */
            while (data[0] > 32) {
                if (!isValidMethodChar(data[0]) ) {
                    return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_METHOD);
                }
                data++;

            }
            if(start == data)  [[unlikely]] {
                return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_METHOD);
            }
            if (data - start < 2) [[unlikely]] {
                return ConsumeRequestLineResult::shortRead();
            }


            bool isHTTPMethod = (__builtin_expect(data[1] == '/', 1));
            bool isConnect = ((data - start) == 7 && memcmp(start, "CONNECT", 7) == 0);
            /* Also accept proxy-style absolute URLs (http://... or https://...) as valid request targets */
            bool isProxyStyleURL = !isHTTPMethod && !isConnect && data[0] == 32 && isHTTPorHTTPSPrefixForProxies(data + 1, end) == 1;
            if (isHTTPMethod || isConnect || isProxyStyleURL) [[likely]] {
                header.key = {start, (size_t) (data - start)};
                data++;
                if(!isValidMethod(header.key, useStrictMethodValidation)) {
                    return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_METHOD);
                }
                /* Scan for less than 33 or >= 127 (catches post padded CR and invalid URL bytes) */
                start = data;
                for (; true; data += 8) {
                    uint64_t word;
                    memcpy(&word, data, sizeof(uint64_t));
                    if (hasLess(word, 33) || hasLess(word ^ 0x7f7f7f7f7f7f7f7fULL, 1)) {
                        while (*(unsigned char *)data > 32 && *(unsigned char *)data != 127) data++;
                        unsigned char stopByte = *(unsigned char *)data;
                        if (data < end && stopByte != ' ' && stopByte != '\r') {
                            return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_URL);
                        }
                        if(maxHeaderSize && (uintptr_t)(data - start) > maxHeaderSize) {
                            return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                        }
                        /* Now we stand on space */
                        header.value = {start, (size_t) (data - start)};
                        auto nextPosition = data + 11;
                        /* Check that the following is http 1.1 */
                        if (nextPosition >= end) {
                            /* Whatever we have must be part of the version string */
                            if (memcmp(" HTTP/1.1\r\n", data, std::min<unsigned int>(11, (unsigned int) (end - data))) == 0) {
                                return ConsumeRequestLineResult::shortRead(false, isConnect);
                            } else if (memcmp(" HTTP/1.0\r\n", data, std::min<unsigned int>(11, (unsigned int) (end - data))) == 0) {
                                /*Indicates that the request line is ancient HTTP*/
                                return ConsumeRequestLineResult::shortRead(true, isConnect);
                            }
                            return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_HTTP_VERSION);
                        }
                        if (memcmp(" HTTP/1.1\r\n", data, 11) == 0) {
                            return ConsumeRequestLineResult::success(nextPosition, false, isConnect);
                        } else if (memcmp(" HTTP/1.0\r\n", data, 11) == 0) {
                            /*Indicates that the request line is ancient HTTP*/
                            return ConsumeRequestLineResult::success(nextPosition, true, isConnect);
                        }
                        /* If we stand at the post padded CR, we have fragmented input so try again later */
                        if (data[0] == '\r') {
                            return ConsumeRequestLineResult::shortRead(false, isConnect);
                        }
                        /* This is an error */
                        return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_HTTP_VERSION);
                    }
                }
            }

            /* If we stand at the post padded CR, we have fragmented input so try again later */
            if (data[0] == '\r') {
                return ConsumeRequestLineResult::shortRead(false, isConnect);
            }

            if (data[0] == 32) {
                switch (isHTTPorHTTPSPrefixForProxies(data + 1, end)) {
                    // If we haven't received enough data to check if it's http:// or https://, let's try again later
                    case -1:
                        return ConsumeRequestLineResult::shortRead(false, isConnect);
                    // Otherwise, if it's not http:// or https://, return 400
                    default:
                        return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_REQUEST);
                }
            }

            return ConsumeRequestLineResult::error(HTTP_HEADER_PARSER_ERROR_INVALID_HTTP_VERSION);
        }

        /* RFC 9110: 5.5 Field Values (TLDR; anything above 31 is allowed; htab (9) is also allowed)
        * Field values are usually constrained to the range of US-ASCII characters [...]
        * Field values containing CR, LF, or NUL characters are invalid and dangerous [...]
        * Field values containing other CTL characters are also invalid. */
        static inline char * tryConsumeFieldValue(char *p) {
            for (; true; p += 8) {
                uint64_t word;
                memcpy(&word, p, sizeof(uint64_t));
                if (hasLess(word, 32)) {
                    while (*(unsigned char *)p > 31) p++;
                    return p;
                }
            }
        }

        /* End is only used for the proxy parser. The HTTP parser recognizes "\ra" as invalid "\r\n" scan and breaks. */
        static HttpParserResult getHeaders(char *postPaddedBuffer, char *end, struct HttpRequest::Header *headers, void *reserved, bool &isAncientHTTP, bool &isConnectRequest, bool useStrictMethodValidation, uint64_t maxHeaderSize, uint64_t maxHeadersCount = 0, bool lenientHeaders = false) {
            char *preliminaryKey, *preliminaryValue, *start = postPaddedBuffer;
            #ifdef UWS_WITH_PROXY
                /* ProxyParser is passed as reserved parameter */
                ProxyParser *pp = (ProxyParser *) reserved;

                /* Parse PROXY protocol */
                auto [done, offset] = pp->parse({postPaddedBuffer, (size_t) (end - postPaddedBuffer)});
                if (!done) {
                    /* We do not reset the ProxyParser (on filure) since it is tied to this
                    * connection, which is really only supposed to ever get one PROXY frame
                    * anyways. We do however allow multiple PROXY frames to be sent (overwrites former). */
                    return 0;
                } else {
                    /* We have consumed this data so skip it */
                    postPaddedBuffer += offset;
                }
            #else
                /* This one is unused */
                (void) reserved;
                (void) end;
            #endif

            /* It is critical for fallback buffering logic that we only return with success
            * if we managed to parse a complete HTTP request (minus data). Returning success
            * for PROXY means we can end up succeeding, yet leaving bytes in the fallback buffer
            * which is then removed, and our counters to flip due to overflow and we end up with a crash */

            /* The request line is different from the field names / field values */
            auto requestLineResult = consumeRequestLine(postPaddedBuffer, end, headers[0], useStrictMethodValidation, maxHeaderSize);

            if (requestLineResult.isErrorOrShortRead()) {
                /* Error - invalid request line */
                /* Assuming it is 505 HTTP Version Not Supported */
                switch (requestLineResult.headerParserError) {
                    case HTTP_HEADER_PARSER_ERROR_INVALID_HTTP_VERSION:
                        return HttpParserResult::error(HTTP_ERROR_505_HTTP_VERSION_NOT_SUPPORTED, HTTP_PARSER_ERROR_INVALID_HTTP_VERSION);
                    case HTTP_HEADER_PARSER_ERROR_INVALID_REQUEST:
                        return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_REQUEST);
                    case HTTP_HEADER_PARSER_ERROR_INVALID_METHOD:
                        return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_METHOD);
                    case HTTP_HEADER_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE:
                        return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                    case HTTP_HEADER_PARSER_ERROR_INVALID_URL:
                        return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_URL);
                    default: {
                        /* Short read */
                    }
                }
                return HttpParserResult::shortRead();
            }
            postPaddedBuffer = requestLineResult.position;

            if(requestLineResult.isAncientHTTP) {
                isAncientHTTP = true;
            }
            if(requestLineResult.isConnect) {
                isConnectRequest = true;
            }
            /* No request headers found */
            const char * headerStart = (headers[0].key.length() > 0) ? headers[0].key.data() : end;

            /* Check if we can see if headers follow or not */
            if (postPaddedBuffer + 2 > end) {
                /* Not enough data to check for \r\n */
                return HttpParserResult::shortRead();
            }

            /* Check for empty headers (no headers, just \r\n) */
            if (postPaddedBuffer[0] == '\r' && postPaddedBuffer[1] == '\n') {
                /* Valid request with no headers - write null terminator like the normal path */
                headers[1].key = std::string_view(nullptr, 0);
                return HttpParserResult::success((unsigned int) ((postPaddedBuffer + 2) - start));
            }

            headers++;

            const unsigned int maxHeadersLoop = (maxHeadersCount && maxHeadersCount < UWS_HTTP_MAX_HEADERS_COUNT - 2)
                ? static_cast<unsigned int>(maxHeadersCount + 1)
                : (UWS_HTTP_MAX_HEADERS_COUNT - 1);
            for (unsigned int i = 1; i < maxHeadersLoop; i++) {
                /* Lower case and consume the field name */
                preliminaryKey = postPaddedBuffer;
                postPaddedBuffer = consumeFieldName(postPaddedBuffer);
                headers->key = std::string_view(preliminaryKey, (size_t) (postPaddedBuffer - preliminaryKey));
                if(maxHeaderSize && (uintptr_t)(postPaddedBuffer - headerStart) > maxHeaderSize) {
                    return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                }
                /* We should not accept whitespace between key and colon, so colon must foloow immediately */
                if (postPaddedBuffer[0] != ':') {
                    /* If we stand at the end, we are fragmented */
                    if (postPaddedBuffer == end) {
                        return HttpParserResult::shortRead();
                    }
                    /* Error: invalid chars in field name */
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN);
                }
                /* RFC 9112 5.1: field-name is a non-empty token. An empty name would also
                 * collide with the end-of-headers sentinel and hide later headers from the
                 * Content-Length / Transfer-Encoding request-smuggling checks. */
                if (headers->key.length() == 0) {
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN);
                }
                postPaddedBuffer++;

                preliminaryValue = postPaddedBuffer;
                /* The goal of this call is to find next "\r\n", or any invalid field value chars, fast */
                while (true) {
                    postPaddedBuffer = tryConsumeFieldValue(postPaddedBuffer);
                    /* If this is not CR then we caught some stinky invalid char on the way */
                    if (postPaddedBuffer[0] != '\r') {
                        /* If TAB then keep searching */
                        if (postPaddedBuffer[0] == '\t') {
                            postPaddedBuffer++;
                            continue;
                        }
                        if (lenientHeaders) {
                            unsigned char c = (unsigned char)postPaddedBuffer[0];
                            if (c != '\n' && c != '\0' && (c < 0x20 || c == 0x7f)) {
                                postPaddedBuffer++;
                                continue;
                            }
                        }
                        /* Error - invalid chars in field value */
                        return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN);
                    }
                    break;
                }
                if(maxHeaderSize && (uintptr_t)(postPaddedBuffer - headerStart) > maxHeaderSize) {
                    return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                }
                if (end - postPaddedBuffer < 2) {
                    return HttpParserResult::shortRead();
                }
                /* We fence end[0] with \r, followed by end[1] being something that is "not \n", to signify "not found".
                    * This way we can have this one single check to see if we found \r\n WITHIN our allowed search space. */
                if (postPaddedBuffer[1] == '\n') {
                    /* Store this header, it is valid */
                    headers->value = std::string_view(preliminaryValue, (size_t) (postPaddedBuffer - preliminaryValue));
                    postPaddedBuffer += 2;
                    /* Trim trailing whitespace (SP, HTAB) per RFC 9110 Section 5.5 */
                    while (headers->value.length() && isHTTPHeaderValueWhitespace(headers->value.back())) {
                        headers->value.remove_suffix(1);
                    }

                    /* Trim initial whitespace (SP, HTAB) per RFC 9110 Section 5.5 */
                    while (headers->value.length() && isHTTPHeaderValueWhitespace(headers->value.front())) {
                        headers->value.remove_prefix(1);
                    }

                    if(maxHeaderSize && (uintptr_t)(postPaddedBuffer - headerStart) > maxHeaderSize) {
                        return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                    }
                    headers++;

                    /* We definitely have at least one header (or request line), so check if we are done */
                    if (*postPaddedBuffer == '\r') {
                        if (postPaddedBuffer[1] == '\n') {
                            /* This cann take the very last header space */
                            headers->key = std::string_view(nullptr, 0);
                            return HttpParserResult::success((unsigned int) ((postPaddedBuffer + 2) - start));
                        } else {
                            /* \r\n\r plus non-\n letter is malformed request, or simply out of search space */
                            if (postPaddedBuffer + 1 < end) {
                                return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_REQUEST);
                            }
                            return HttpParserResult::shortRead();
                        }
                    }
                } else {

                    if(postPaddedBuffer[0] == '\r') {
                        // invalid char after \r
                        return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_REQUEST);
                    }
                    /* We are either out of search space or this is a malformed request */
                    return HttpParserResult::shortRead();
                }
            }
            /* We ran out of header space, too large request */
            return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
        }

    enum class TrailerStatus {
        NEED_MORE_DATA,
        DONE,
        ERROR_400,
        ERROR_400_CONTENT_LENGTH,
        ERROR_400_TRANSFER_ENCODING,
        ERROR_400_STRICT,
        ERROR_400_LF_EXPECTED,
        ERROR_431,
    };

    static inline TrailerStatus parseTrailerLine(std::string_view line, std::string_view &name, std::string_view &value, bool lenientHeaders) {
        size_t colonPos = 0;
        while (colonPos < line.length()) {
            unsigned char c = static_cast<unsigned char>(line[colonPos]);
            if (!isFieldNameByte(c)) {
                break;
            }
            colonPos++;
        }
        if (colonPos == 0 || colonPos >= line.length() || line[colonPos] != ':') {
            return TrailerStatus::ERROR_400;
        }
        std::string_view rawValue = line.substr(colonPos + 1);
        while (!rawValue.empty() && (rawValue.front() == ' ' || rawValue.front() == '\t')) {
            rawValue.remove_prefix(1);
        }
        bool sawValueByte = false;
        for (unsigned char c : rawValue) {
            if (c == '\r') {
                return sawValueByte ? TrailerStatus::ERROR_400_LF_EXPECTED : TrailerStatus::ERROR_400_STRICT;
            }
            if ((c < 0x20 && c != '\t') || c == 0x7f) {
                if (!lenientHeaders || c == '\n' || c == '\0') {
                    return TrailerStatus::ERROR_400;
                }
            }
            sawValueByte = true;
        }
        while (!rawValue.empty() && (rawValue.back() == ' ' || rawValue.back() == '\t')) {
            rawValue.remove_suffix(1);
        }
        name = line.substr(0, colonPos);
        value = rawValue;
        return TrailerStatus::DONE;
    }

    TrailerStatus consumeTrailers(std::string_view &data, uint64_t maxHeaderSize, uint64_t maxHeadersCount, bool lenientHeaders, bool lenientTransferEncoding, MoveOnlyFunction<void(std::string_view, std::string_view)> &trailerHandler) {
        const size_t maxAllowedTrailerBytes = maxHeaderSize
            ? static_cast<size_t>(std::min<uint64_t>(maxHeaderSize, std::numeric_limits<size_t>::max()))
            : MAX_FALLBACK_SIZE;
        const uint64_t effectiveMaxHeadersCount = maxHeadersCount ? maxHeadersCount : UWS_HTTP_MAX_HEADERS_COUNT;

        if (!fallback.empty()) {
            if (!data.empty() && fallback.back() == '\r' && data[0] != '\n') {
                bool lineStart = (fallback.size() == 1);
                fallback.clear();
                return lineStart ? TrailerStatus::ERROR_400_STRICT : TrailerStatus::ERROR_400;
            }
            size_t nlPos = data.find('\n');
            if (nlPos == std::string_view::npos) {
                size_t crPos = data.find('\r');
                if (crPos != std::string_view::npos && crPos + 1 < data.length()) {
                    fallback.clear();
                    return TrailerStatus::ERROR_400;
                }
                if (trailerBytes + fallback.length() + data.length() > maxAllowedTrailerBytes) {
                    fallback.clear();
                    return TrailerStatus::ERROR_431;
                }
                fallback.append(data.data(), data.length());
                data.remove_prefix(data.length());
                return TrailerStatus::NEED_MORE_DATA;
            }
            if (trailerBytes + fallback.length() + nlPos + 1 > maxAllowedTrailerBytes) {
                fallback.clear();
                return TrailerStatus::ERROR_431;
            }
            fallback.append(data.data(), nlPos + 1);
            data.remove_prefix(nlPos + 1);

            if (fallback.length() < 2 || fallback[fallback.length() - 2] != '\r') {
                fallback.clear();
                return TrailerStatus::ERROR_400;
            }
            trailerBytes += fallback.length();
            if (fallback.length() == 2) {
                fallback.clear();
                trailerCount = 0;
                trailerBytes = 0;
                return TrailerStatus::DONE;
            }
            std::string_view line(fallback.data(), fallback.length() - 2);
            std::string_view name;
            std::string_view value;
            TrailerStatus parseStatus = parseTrailerLine(line, name, value, lenientHeaders);
            if (parseStatus != TrailerStatus::DONE) {
                fallback.clear();
                return parseStatus;
            }
            if (!lenientTransferEncoding) {
                if (name.length() == 14 && !strncasecmp(name.data(), "content-length", 14)) {
                    fallback.clear();
                    return TrailerStatus::ERROR_400_CONTENT_LENGTH;
                }
                if (name.length() == 17 && !strncasecmp(name.data(), "transfer-encoding", 17)) {
                    fallback.clear();
                    return TrailerStatus::ERROR_400_TRANSFER_ENCODING;
                }
            }
            if (trailerCount >= effectiveMaxHeadersCount) {
                fallback.clear();
                return TrailerStatus::ERROR_431;
            }
            trailerCount++;
            if (trailerHandler) {
                trailerHandler(name, value);
            }
            fallback.clear();
        }

        while (!data.empty()) {
            size_t nlPos = data.find('\n');
            if (nlPos == std::string_view::npos) {
                size_t crPos = data.find('\r');
                if (crPos != std::string_view::npos && crPos + 1 < data.length()) {
                    return crPos == 0 ? TrailerStatus::ERROR_400_STRICT : TrailerStatus::ERROR_400;
                }
                if (trailerBytes + data.length() > maxAllowedTrailerBytes) {
                    return TrailerStatus::ERROR_431;
                }
                fallback.append(data.data(), data.length());
                data.remove_prefix(data.length());
                return TrailerStatus::NEED_MORE_DATA;
            }
            if (nlPos == 0 || data[nlPos - 1] != '\r') {
                return TrailerStatus::ERROR_400;
            }
            trailerBytes += nlPos + 1;
            if (trailerBytes > maxAllowedTrailerBytes) {
                return TrailerStatus::ERROR_431;
            }
            if (nlPos == 1) {
                data.remove_prefix(2);
                trailerCount = 0;
                trailerBytes = 0;
                return TrailerStatus::DONE;
            }
            std::string_view line = data.substr(0, nlPos - 1);
            std::string_view name;
            std::string_view value;
            TrailerStatus parseStatus = parseTrailerLine(line, name, value, lenientHeaders);
            if (parseStatus != TrailerStatus::DONE) {
                return parseStatus;
            }
            if (!lenientTransferEncoding) {
                if (name.length() == 14 && !strncasecmp(name.data(), "content-length", 14)) {
                    return TrailerStatus::ERROR_400_CONTENT_LENGTH;
                }
                if (name.length() == 17 && !strncasecmp(name.data(), "transfer-encoding", 17)) {
                    return TrailerStatus::ERROR_400_TRANSFER_ENCODING;
                }
            }
            if (trailerCount >= effectiveMaxHeadersCount) {
                return TrailerStatus::ERROR_431;
            }
            trailerCount++;
            if (trailerHandler) {
                trailerHandler(name, value);
            }
            data.remove_prefix(nlPos + 1);
        }

        return TrailerStatus::NEED_MORE_DATA;
    }

    HttpParserResult consumeChunkedWithTrailers(
        std::string_view &dataToConsume,
        uint64_t maxHeaderSize,
        uint64_t maxHeadersCount,
        bool lenientHeaders,
        bool lenientTransferEncoding,
        void *user,
        unsigned int errorOffset,
        MoveOnlyFunction<void *(void *, std::string_view, bool)> &dataHandler,
        MoveOnlyFunction<void(std::string_view, std::string_view)> &trailerHandler)
    {
        for (auto chunk : uWS::ChunkIterator(&dataToConsume, &remainingStreamingBytes, true, &chunkExtensionBytes)) {
            if (!chunk.empty()) {
                void *returnedUser = dataHandler(user, chunk, false);
                if (returnedUser != user) {
                    return HttpParserResult::success(errorOffset, returnedUser);
                }
            }
        }
        if (isParsingChunkExtensionTooLarge(remainingStreamingBytes)) [[unlikely]] {
            return HttpParserResult::error(HTTP_ERROR_413_CONTENT_TOO_LARGE, HTTP_PARSER_ERROR_INVALID_CHUNKED_ENCODING);
        }
        if (isParsingInvalidChunkedEncoding(remainingStreamingBytes)) [[unlikely]] {
            return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_CHUNKED_ENCODING);
        }
        if (isParsingChunkTrailers(remainingStreamingBytes)) {
            TrailerStatus status = consumeTrailers(dataToConsume, maxHeaderSize, maxHeadersCount, lenientHeaders, lenientTransferEncoding, trailerHandler);
            switch (status) {
                case TrailerStatus::NEED_MORE_DATA:
                    break;
                case TrailerStatus::DONE: {
                    remainingStreamingBytes = 0;
                    void *returnedUser = dataHandler(user, {}, true);
                    if (returnedUser != user) {
                        return HttpParserResult::success(errorOffset, returnedUser);
                    }
                    break;
                }
                case TrailerStatus::ERROR_400:
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_HEADER_TOKEN);
                case TrailerStatus::ERROR_400_CONTENT_LENGTH:
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_TRAILER_CONTENT_LENGTH);
                case TrailerStatus::ERROR_400_TRANSFER_ENCODING:
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING);
                case TrailerStatus::ERROR_400_STRICT:
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_STRICT);
                case TrailerStatus::ERROR_400_LF_EXPECTED:
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_LF_EXPECTED);
                case TrailerStatus::ERROR_431:
                    return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
            }
        }
        return HttpParserResult::success(0, user);
    }

    static HttpParserResult forwardConnectTrailingBytes(
        char *data,
        unsigned int length,
        unsigned int consumedOffset,
        void *user,
        MoveOnlyFunction<void *(void *, std::string_view, bool)> &dataHandler)
    {
        if (length > 0) {
            void *returnedUser = dataHandler(user, std::string_view(data, length), false);
            return HttpParserResult::success(consumedOffset, returnedUser);
        }
        return HttpParserResult::success(consumedOffset, user);
    }

    /* This is the only caller of getHeaders and is thus the deepest part of the parser. */
    template <bool ConsumeMinimally>
    HttpParserResult fenceAndConsumePostPadded(uint64_t maxHeaderSize, uint64_t maxHeadersCount, bool& isConnectRequest, bool requireHostHeader, bool useStrictMethodValidation, bool lenientHeaders, bool lenientTransferEncoding, char *data, unsigned int length, void *user, void *reserved, HttpRequest *req, MoveOnlyFunction<void *(void *, HttpRequest *)> &requestHandler, MoveOnlyFunction<void *(void *, std::string_view, bool)> &dataHandler, MoveOnlyFunction<void(std::string_view, std::string_view)> &trailerHandler) {

        /* How much data we CONSUMED (to throw away) */
        unsigned int consumedTotal = 0;

        /* Fence two bytes past end of our buffer (buffer has post padded margins).
         * This is to always catch scan for \r but not for \r\n. */
        data[length] = '\r';
        data[length + 1] = 'a'; /* Anything that is not \n, to trigger "invalid request" */
        req->ancientHttp = false;
        for (;length;) {
            if (isClosing) {
                consumedTotal += length;
                break;
            }
            /* RFC 9112 §2.2: ignore empty CRLF lines at request boundary before request-line */
            while (length >= 2 && data[0] == '\r' && data[1] == '\n') {
                data += 2;
                length -= 2;
                consumedTotal += 2;
            }
            if (length == 0) {
                break;
            }
            if (length == 1 && data[0] == '\r') {
                return HttpParserResult::success(consumedTotal, user);
            }
            bool isConnect = isConnectRequest;
            auto result = getHeaders(data, data + length, req->headers, reserved, req->ancientHttp, isConnect, useStrictMethodValidation, maxHeaderSize, maxHeadersCount, lenientHeaders);
            if(result.isError()) {
                return result;
            }
            auto consumed = result.consumedBytes();
            /* Short read */
            if(!consumed) {
                return HttpParserResult::success(consumedTotal, user);
            }
            if (isConnect) {
                isConnectRequest = true;
            }
            data += consumed;
            length -= consumed;
            consumedTotal += consumed;

            /* Even if we could parse it, check for length here as well */
            const uint64_t maxAllowedHeaderSize = maxHeaderSize > BUN_DEFAULT_MAX_HTTP_HEADER_SIZE ? maxHeaderSize : MAX_FALLBACK_SIZE;
            if (consumed > maxAllowedHeaderSize) {
                return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
            }

            /* Add all headers to bloom filter */
            req->bf.reset();

            for (HttpRequest::Header *h = req->headers; (++h)->key.length(); ) {
                req->bf.add(h->key);
            }
            /* Break if no host header (but we can have empty string which is different from nullptr) */
            bool allowMissingHost = useStrictMethodValidation && (isConnectRequest || req->isUpgradeRequest());
            if (!req->ancientHttp && requireHostHeader && !allowMissingHost && !req->getHeader("host").data()) {
                return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_MISSING_HOST_HEADER);
            }

            /* RFC 9112 §3.2: reject requests with more than one Host header field line.
             * node:http keeps the first Host line for Node.js compatibility (where
             * useStrictMethodValidation or lenientHeaders is enabled). */
            if (!useStrictMethodValidation && !lenientHeaders && req->bf.mightHave("host")) {
                bool sawHost = false;
                for (HttpRequest::Header *h = req->headers; (++h)->key.length(); ) {
                    if (HttpRequest::equalsLowercase(h->key, "host")) {
                        if (sawHost) {
                            return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_REQUEST);
                        }
                        sawHost = true;
                    }
                }
            }

            /* RFC 9112 6.3
            * If a message is received with both a Transfer-Encoding and a Content-Length header field,
            * the Transfer-Encoding overrides the Content-Length. Such a message might indicate an attempt
            * to perform request smuggling (Section 11.2) or response splitting (Section 11.1) and
            * ought to be handled as an error. */
            /* RFC 9110 8.6 + RFC 9112 6.3: locate the Content-Length header and, in the
             * same pass, verify every Content-Length header carries the same non-empty
             * value. A single empty value or multiple differing values are ambiguous and
             * must be rejected to prevent request smuggling. The bloom filter short-circuits
             * the common "no Content-Length" case. */
            std::string_view contentLengthString;
            bool sawContentLength = false;
            bool sawTEAfterCL = false;
            if (req->bf.mightHave("content-length")) {
                for (HttpRequest::Header *h = req->headers; (++h)->key.length(); ) {
                    if (HttpRequest::equalsLowercase(h->key, "content-length")) {
                        sawContentLength = true;
                        if (contentLengthString.data() == nullptr) {
                            if (h->value.length() == 0) {
                                return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_EMPTY_CONTENT_LENGTH);
                            }
                            contentLengthString = h->value;
                        } else if (h->value.length() != contentLengthString.length() ||
                                   strncmp(h->value.data(), contentLengthString.data(), contentLengthString.length())) {
                            return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_DUPLICATE_CONTENT_LENGTH);
                        }
                    } else if (sawContentLength && HttpRequest::equalsLowercase(h->key, "transfer-encoding")) {
                        sawTEAfterCL = true;
                    }
                }
            }
            const auto contentLengthStringLen = contentLengthString.length();

            /* Check Transfer-Encoding header validity and conflicts */
            HttpRequest::TransferEncoding transferEncoding = req->getTransferEncoding();
            bool isHandoffRequest = isConnectRequest || req->isUpgradeRequest();

            bool isUntilEofBody = false;
            if (!useStrictMethodValidation && !lenientTransferEncoding) {
                if (transferEncoding.hasNonChunked) {
                    transferEncoding.invalid = true;
                }
                if (transferEncoding.hasHeader && !transferEncoding.has && !isHandoffRequest) {
                    transferEncoding.invalid = true;
                }
            }

            if (lenientTransferEncoding && !isHandoffRequest && !contentLengthStringLen &&
                transferEncoding.has && (!transferEncoding.chunked || transferEncoding.trailingEmpty)) {
                isUntilEofBody = true;
            } else if (!isHandoffRequest && (transferEncoding.invalid || transferEncoding.trailingEmpty || (transferEncoding.has && !transferEncoding.chunked))) {
                transferEncoding.invalid = true;
            }

            bool invalidBeforeDispatch = ((!lenientTransferEncoding || isHandoffRequest) && transferEncoding.chunkedNotLast) ||
                                         (useStrictMethodValidation && sawTEAfterCL) ||
                                         (transferEncoding.has && contentLengthStringLen) ||
                                         (req->ancientHttp && !useStrictMethodValidation && transferEncoding.hasHeader) ||
                                         (!useStrictMethodValidation && !lenientTransferEncoding && transferEncoding.hasHeader && contentLengthStringLen) ||
                                         (!useStrictMethodValidation && !lenientTransferEncoding && !isHandoffRequest && transferEncoding.invalid);

            if (invalidBeforeDispatch) [[unlikely]] {
                /* Invalid Transfer-Encoding (multiple headers or chunked not last - request smuggling attempt) */
                return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING);
            }

            /* Parse query */
            const char *querySeparatorPtr = (const char *) memchr(req->headers->value.data(), '?', req->headers->value.length());
            req->querySeparator = (unsigned int) ((querySeparatorPtr ? querySeparatorPtr : req->headers->value.data() + req->headers->value.length()) - req->headers->value.data());

            // lets check if content len is valid before calling requestHandler
            if (isUntilEofBody) {
                remainingStreamingBytes = STATE_UNTIL_EOF;
            } else if (!isConnectRequest && transferEncoding.has && (!isHandoffRequest || transferEncoding.chunked)) {
                /* We already validated that chunked is last if present, before calling the handler */
                remainingStreamingBytes = STATE_IS_CHUNKED;
                trailerCount = 0;
                trailerBytes = 0;
            } else if(contentLengthStringLen) {
                remainingStreamingBytes = toUnsignedInteger(contentLengthString);
                /* remainingStreamingBytes is overloaded: for Content-Length it holds the raw byte
                 * count, for Transfer-Encoding: chunked it holds the ChunkedEncoding state word.
                 * isParsingChunkedEncoding() distinguishes the two by testing the flag bits, so a
                 * Content-Length value must never reach a flag bit. UINT64_MAX (parse error) is
                 * also caught by this since UINT64_MAX > STATE_SIZE_MASK. */
                if (remainingStreamingBytes > STATE_SIZE_MASK) [[unlikely]] {
                    for (char c : contentLengthString) {
                        if (c < '0' || c > '9') {
                            return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_CONTENT_LENGTH_INVALID_CHAR);
                        }
                    }
                    return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_CONTENT_LENGTH_OVERFLOW);
                }
            }

            /* If returned socket is not what we put in we need
             * to break here as we either have upgraded to
             * WebSockets or otherwise closed the socket. */
            /* Store any remaining data as head for Node.js compat (connect/upgrade events) */
            req->head = std::span<const char>(data, length);
            void *returnedUser = requestHandler(user, req);
            if (returnedUser != user) {
                /* We are upgraded to WebSocket or otherwise broken */
                return HttpParserResult::success(consumedTotal, returnedUser);
            }

            if (!isUntilEofBody && !isHandoffRequest && transferEncoding.invalid && (!lenientTransferEncoding || !transferEncoding.chunked)) [[unlikely]] {
                return HttpParserResult::error(HTTP_ERROR_400_BAD_REQUEST, HTTP_PARSER_ERROR_INVALID_TRANSFER_ENCODING);
            }

            /* The rules at play here according to RFC 9112 for requests are essentially:
             * If both content-length and transfer-encoding then invalid message; must break.
             * If has transfer-encoding then must be chunked regardless of value.
             * If content-length then fixed length even if 0.
             * If none of the above then fixed length is 0. */

            /* RFC 9112 6.3
             * If a message is received with both a Transfer-Encoding and a Content-Length header field,
             * the Transfer-Encoding overrides the Content-Length. */
            if (remainingStreamingBytes == STATE_UNTIL_EOF) {
                if constexpr (!ConsumeMinimally) {
                    if (length > 0) {
                        void *returnedUser = dataHandler(user, std::string_view(data, length), false);
                        consumedTotal += length;
                        if (returnedUser != user) {
                            return HttpParserResult::success(consumedTotal, returnedUser);
                        }
                    }
                    break;
                }
            } else if (!isConnectRequest && transferEncoding.has && (!isHandoffRequest || transferEncoding.chunked)) {
                /* If consume minimally, we do not want to consume anything but we want to mark this as being chunked */
                if constexpr (!ConsumeMinimally) {
                    /* Go ahead and parse it (todo: better heuristics for emitting FIN to the app level) */
                    std::string_view dataToConsume(data, length);
                    HttpParserResult chunkResult = consumeChunkedWithTrailers(dataToConsume, maxHeaderSize, maxHeadersCount, lenientHeaders, lenientTransferEncoding, user, consumedTotal, dataHandler, trailerHandler);
                    if (chunkResult.isError() || chunkResult.returnedData != user) {
                        return chunkResult;
                    }
                    unsigned int consumed = (length - (unsigned int) dataToConsume.length());
                    data = (char *) dataToConsume.data();
                    length = (unsigned int) dataToConsume.length();
                    consumedTotal += consumed;
                    if (isConnectRequest) {
                        HttpParserResult res = forwardConnectTrailingBytes(data, length, consumedTotal + length, user, dataHandler);
                        if (res.returnedData != user) {
                            return res;
                        }
                        consumedTotal += length;
                        break;
                    }
                }
            } else if (!isConnectRequest && contentLengthStringLen) {
                if constexpr (!ConsumeMinimally) {
                    unsigned int emittable = (unsigned int) std::min<uint64_t>(remainingStreamingBytes, length);
                    remainingStreamingBytes -= emittable;
                    void *returnedUser = dataHandler(user, std::string_view(data, emittable), remainingStreamingBytes == 0);

                    data += emittable;
                    length -= emittable;
                    consumedTotal += emittable;

                    if (returnedUser != user) {
                        return HttpParserResult::success(consumedTotal, returnedUser);
                    }
                    if (isConnectRequest) {
                        HttpParserResult res = forwardConnectTrailingBytes(data, length, consumedTotal + length, user, dataHandler);
                        if (res.returnedData != user) {
                            return res;
                        }
                        consumedTotal += length;
                        break;
                    }
                }
            } else if(isConnectRequest) {
                // This only serves to mark that the connect request read all headers
                // and can start emitting data. Don't try to parse remaining data as HTTP -
                // it's pipelined data that we've already captured in req->head.
                remainingStreamingBytes = STATE_IS_CHUNKED;
                trailerCount = 0;
                trailerBytes = 0;
                // Mark remaining data as consumed and break - it's not HTTP
                consumedTotal += length;
                break;
            } else {
                /* If we came here without a body; emit an empty data chunk to signal no data */
                void *returnedUser = dataHandler(user, {}, true);
                if (returnedUser != user) {
                    return HttpParserResult::success(consumedTotal, returnedUser);
                }
                if (isConnectRequest) {
                    remainingStreamingBytes = STATE_IS_CHUNKED;
                trailerCount = 0;
                trailerBytes = 0;
                    consumedTotal += length;
                    break;
                }
                if (isHandoffRequest) {
                    consumedTotal += length;
                    break;
                }
            }

            /* Consume minimally should break as easrly as possible */
            if constexpr (ConsumeMinimally) {
                break;
            }
        }

        return HttpParserResult::success(consumedTotal, user);
    }

public:
    HttpParserResult consumePostPadded(uint64_t maxHeaderSize, uint64_t maxHeadersCount, bool& isConnectRequest, bool requireHostHeader, bool useStrictMethodValidation, bool lenientHeaders, bool lenientTransferEncoding, char *data, unsigned int length, void *user, void *reserved, MoveOnlyFunction<void *(void *, HttpRequest *)> &&requestHandler, MoveOnlyFunction<void *(void *, std::string_view, bool)> &&dataHandler, MoveOnlyFunction<void(std::string_view, std::string_view)> &&trailerHandler = {}) {
        const size_t maxFallbackSize = maxHeaderSize > BUN_DEFAULT_MAX_HTTP_HEADER_SIZE
            ? static_cast<size_t>(std::min<uint64_t>(maxHeaderSize, std::numeric_limits<size_t>::max()))
            : BUN_DEFAULT_MAX_HTTP_HEADER_SIZE;
        /* This resets BloomFilter by construction, but later we also reset it again.
        * Optimize this to skip resetting twice (req could be made global) */
        HttpRequest req;
        unsigned int packetOffset = 0;
        if (remainingStreamingBytes == 0 && isClosing) {
            return HttpParserResult::success(0, user);
        }
        if (remainingStreamingBytes || isConnectRequest) {
            if (isConnectRequest) {
                dataHandler(user, std::string_view(data ? data : "", length), false);
                return HttpParserResult::success(0, user);
            } else if (remainingStreamingBytes == STATE_UNTIL_EOF) {
                void *returnedUser = dataHandler(user, std::string_view(data ? data : "", length), false);
                return HttpParserResult::success(0, returnedUser);
            } else if (isParsingChunkedEncoding(remainingStreamingBytes)) {
                 /* It's either chunked or with a content-length */
                std::string_view dataToConsume(data ? data : "", length);
                HttpParserResult chunkResult = consumeChunkedWithTrailers(dataToConsume, maxHeaderSize, maxHeadersCount, lenientHeaders, lenientTransferEncoding, user, 0, dataHandler, trailerHandler);
                if (chunkResult.isError() || chunkResult.returnedData != user) {
                    return chunkResult;
                }
                unsigned int chunkConsumed = length - (unsigned int) dataToConsume.length();
                packetOffset += chunkConsumed;
                data = (char *) dataToConsume.data();
                length = (unsigned int) dataToConsume.length();
                if (isConnectRequest) {
                    return forwardConnectTrailingBytes(data, length, 0, user, dataHandler);
                }
            } else {

                // this is exactly the same as below!
                // todo: refactor this
                if (remainingStreamingBytes >= length) {
                    remainingStreamingBytes -= length;
                    void *returnedUser = dataHandler(user, std::string_view(data ? data : "", length), remainingStreamingBytes == 0);
                    return HttpParserResult::success(0, returnedUser);
                } else {
                    unsigned int emittable = (unsigned int) remainingStreamingBytes;
                    remainingStreamingBytes = 0;
                    void *returnedUser = dataHandler(user, std::string_view(data ? data : "", emittable), remainingStreamingBytes == 0);

                    packetOffset += emittable;
                    data += emittable;
                    length -= emittable;

                    if (returnedUser != user) {
                        return HttpParserResult::success(packetOffset, returnedUser);
                    }
                    if (isConnectRequest) {
                        return forwardConnectTrailingBytes(data, length, 0, user, dataHandler);
                    }
                }
            }

        } else if (fallback.length()) {
            unsigned int had = (unsigned int) fallback.length();

            size_t maxCopyDistance = std::min<size_t>(maxFallbackSize - fallback.length(), (size_t) length);

            /* We don't want fallback to be short string optimized, since we want to move it */
            fallback.reserve(fallback.length() + maxCopyDistance + std::max<unsigned int>(MINIMUM_HTTP_POST_PADDING, sizeof(std::string)));
            if (data && maxCopyDistance) {
                fallback.append(data, maxCopyDistance);
            }

            // break here on break
            std::string buf = std::move(fallback);
            fallback.clear();
            HttpParserResult consumed = fenceAndConsumePostPadded<true>(maxHeaderSize, maxHeadersCount, isConnectRequest, requireHostHeader, useStrictMethodValidation, lenientHeaders, lenientTransferEncoding, buf.data(), (unsigned int) buf.length(), user, reserved, &req, requestHandler, dataHandler, trailerHandler);
            /* Return data will be different than user if we are upgraded to WebSocket or have an error */
            if (consumed.returnedData != user) {
                if (!consumed.httpErrorStatusCode()) {
                    if (consumed.consumedBytes() >= had) {
                        consumed.errorStatusCodeOrConsumedBytes -= had;
                    } else {
                        consumed.errorStatusCodeOrConsumedBytes = 0;
                    }
                }
                return consumed;
            }
            /* safe to call consumed.consumedBytes() because consumed.returnedData == user */
            auto consumedBytes = consumed.consumedBytes();
            if (consumedBytes) {

                /* This logic assumes that we consumed everything in fallback buffer.
                * This is critically important, as we will get an integer overflow in case
                * of "had" being larger than what we consumed, and that we would drop data */
                unsigned int delta = consumedBytes - had;
                packetOffset += delta;
                data += delta;
                length -= delta;

                if (remainingStreamingBytes) {
                    if(isConnectRequest) {
                        dataHandler(user, std::string_view(data ? data : "", length), false);
                        return HttpParserResult::success(0, user);
                    } else if (remainingStreamingBytes == STATE_UNTIL_EOF) {
                        void *returnedUser = dataHandler(user, std::string_view(data ? data : "", length), false);
                        return HttpParserResult::success(0, returnedUser);
                    } else if (isParsingChunkedEncoding(remainingStreamingBytes)) {
                        /* It's either chunked or with a content-length */
                        std::string_view dataToConsume(data ? data : "", length);
                        HttpParserResult chunkResult = consumeChunkedWithTrailers(dataToConsume, maxHeaderSize, maxHeadersCount, lenientHeaders, lenientTransferEncoding, user, packetOffset, dataHandler, trailerHandler);
                        if (chunkResult.isError() || chunkResult.returnedData != user) {
                            return chunkResult;
                        }
                        unsigned int chunkConsumed = length - (unsigned int) dataToConsume.length();
                        packetOffset += chunkConsumed;
                        data = (char *) dataToConsume.data();
                        length = (unsigned int) dataToConsume.length();
                        if (isConnectRequest) {
                            return forwardConnectTrailingBytes(data, length, 0, user, dataHandler);
                        }
                    } else {
                        // this is exactly the same as above!
                        if (remainingStreamingBytes >= (unsigned int) length) {
                            remainingStreamingBytes -= length;
                            void *returnedUser = dataHandler(user, std::string_view(data ? data : "", length), remainingStreamingBytes == 0);
                            return HttpParserResult::success(0, returnedUser);
                        } else {
                            unsigned int emittable = (unsigned int) remainingStreamingBytes;
                            remainingStreamingBytes = 0;
                            void *returnedUser = dataHandler(user, std::string_view(data ? data : "", emittable), remainingStreamingBytes == 0);

                            packetOffset += emittable;
                            data += emittable;
                            length -= emittable;

                            if (returnedUser != user) {
                                return HttpParserResult::success(packetOffset, returnedUser);
                            }
                            if (isConnectRequest) {
                                return forwardConnectTrailingBytes(data, length, 0, user, dataHandler);
                            }
                        }
                    }
                }

            } else {
                fallback = std::move(buf);
                if (fallback.length() == maxFallbackSize) {
                    return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
                }
                return HttpParserResult::success(0, user);
            }
        }

        if (remainingStreamingBytes == 0 && isClosing) {
            return HttpParserResult::success(0, user);
        }

        HttpParserResult consumed = fenceAndConsumePostPadded<false>(maxHeaderSize, maxHeadersCount, isConnectRequest, requireHostHeader, useStrictMethodValidation, lenientHeaders, lenientTransferEncoding, data, length, user, reserved, &req, requestHandler, dataHandler, trailerHandler);
        /* Return data will be different than user if we are upgraded to WebSocket or have an error */
        if (consumed.returnedData != user) {
            if (!consumed.httpErrorStatusCode()) {
                consumed.errorStatusCodeOrConsumedBytes += packetOffset;
            }
            return consumed;
        }
        /* safe to call consumed.consumedBytes() because consumed.returnedData == user */
        auto consumedBytes = consumed.consumedBytes();

        data += consumedBytes;
        length -= consumedBytes;

        if (data && length) {
            if (length < maxFallbackSize) {
                fallback.append(data, length);
            } else {
                return HttpParserResult::error(HTTP_ERROR_431_REQUEST_HEADER_FIELDS_TOO_LARGE, HTTP_PARSER_ERROR_REQUEST_HEADER_FIELDS_TOO_LARGE);
            }
        }

        // added for now
        return HttpParserResult::success(0, user);
    }

    bool hasIncompleteMessage() const {
        return remainingStreamingBytes != 0 || !fallback.empty();
    }

    bool hasIncompleteHeaders() const {
        return remainingStreamingBytes == 0 && !fallback.empty();
    }

    bool isUntilEof() const {
        return remainingStreamingBytes == STATE_UNTIL_EOF;
    }

    void clearUntilEof() {
        if (remainingStreamingBytes == STATE_UNTIL_EOF) {
            remainingStreamingBytes = 0;
        }
    }
};

}
