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

#ifndef UWS_UTILITIES_H
#define UWS_UTILITIES_H

/* Various common utilities */

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

extern "C" int16_t Bun__HTTPMethod__from(const char *str, size_t len);

namespace uWS {
namespace utils {

static constexpr size_t U64_MAX_DIGITS = std::numeric_limits<uint64_t>::digits10 + 1;

/* RFC 9110 §8.6: 1xx informational and 204 No Content must not include Content-Length. */
inline bool isStatusWithoutBody(std::string_view status) {
    if (status.size() < 3) return false;
    if (status.size() > 3 && status[3] != ' ') return false;
    return status[0] == '1' || (status[0] == '2' && status[1] == '0' && status[2] == '4');
}

inline int u32toaHex(uint32_t value, char *dst) {
    char palette[] = "0123456789abcdef";
    char temp[10];
    char *p = temp;
    do {
        *p++ = palette[value % 16];
        value /= 16;
    } while (value > 0);

    int ret = (int) (p - temp);

    do {
        *dst++ = *--p;
    } while (p != temp);

    return ret;
}

inline int u64toa(uint64_t value, char *dst) {
    char temp[20];
    char *p = temp;
    do {
        *p++ = (char) ((value % 10) + '0');
        value /= 10;
    } while (value > 0);

    int ret = (int) (p - temp);

    do {
        *dst++ = *--p;
    } while (p != temp);

    return ret;
}

}

static inline bool asciiIEquals(std::string_view a, const char *lower) {
    for (size_t i = 0; i < a.size(); i++) if ((a[i] | 0x20) != lower[i]) return false;
    return true;
}
static inline bool isExpect100Continue(std::string_view expect) {
    return expect.size() == 12 && asciiIEquals(expect, "100-continue");
}
inline constexpr std::array<bool, 256> tokenBytes = [] {
    std::array<bool, 256> table{};
    for (unsigned char c : std::string_view{"!#$%&'*+-.^_`|~0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"}) table[c] = true;
    return table;
}();
static inline bool isTokenByte(unsigned char c) { return tokenBytes[c]; }
static inline bool isToken(std::string_view s) {
    if (s.empty()) return false;
    for (unsigned char c : s) if (!isTokenByte(c)) return false;
    return true;
}
static inline bool isKnownMethod(std::string_view method) {
    for (unsigned char c : method) if (!((c >= 'A' && c <= 'Z') || c == '-')) return false;
    return Bun__HTTPMethod__from(method.data(), method.size()) != -1;
}
static constexpr uint64_t NO_CONTENT_LENGTH = UINT64_MAX;
static inline bool declaresBodyOverLimit(uint64_t contentLength, uint64_t maxRequestBodySize) {
    return contentLength != NO_CONTENT_LENGTH && contentLength > maxRequestBodySize;
}
static inline uint64_t parseContentLength(std::string_view value) {
    if (value.empty() || value.length() > 18) return UINT64_MAX;
    uint64_t length = 0;
    for (char c : value) {
        if (c < '0' || c > '9') return UINT64_MAX;
        length = length * 10 + (uint64_t) (c - '0');
    }
    return length;
}
enum class ResponseField : uint8_t { Other, Date, ContentLength, Connection, TransferEncoding, HopByHop };
static inline ResponseField classifyResponseField(std::string_view name, std::string_view value) {
    switch (name.size()) {
    case 2: if (asciiIEquals(name, "te") && !(value.size() == 8 && asciiIEquals(value, "trailers"))) return ResponseField::HopByHop; break;
    case 4: if (asciiIEquals(name, "date")) return ResponseField::Date; break;
    case 7: if (asciiIEquals(name, "upgrade")) return ResponseField::HopByHop; break;
    case 10: if (asciiIEquals(name, "connection")) return ResponseField::Connection; if (asciiIEquals(name, "keep-alive")) return ResponseField::HopByHop; break;
    case 14: if (asciiIEquals(name, "content-length")) return ResponseField::ContentLength; break;
    case 16: if (asciiIEquals(name, "proxy-connection")) return ResponseField::HopByHop; break;
    case 17: if (asciiIEquals(name, "transfer-encoding")) return ResponseField::TransferEncoding; break;
    }
    return ResponseField::Other;
}
static constexpr uint8_t timeoutAfterStop(unsigned int idleTimeout) {
    return idleTimeout && idleTimeout < 10 ? (uint8_t) idleTimeout : 10;
}
static constexpr uint64_t HTTP_MIN_THROUGHPUT_BYTES_PER_SECOND = 16 * 1024;
struct IdleTimeout {
    template <typename S = ::us_socket_t>
    void arm(S *s, unsigned int seconds) {
        us_socket_timeout(s, seconds);
        if (s->flags.last_write_failed) [[unlikely]] {
            if (!seconds || us_socket_delivered_bytes(s, &deliveredBytes) != 0) {
                deliveredBytes = UINT64_MAX;
            }
        }
    }
    template <typename S = ::us_socket_t>
    bool rearmIfPeerStillReads(S *s, unsigned int seconds) {
        if (!s->flags.last_write_failed || !us_socket_delivered_since(s, &deliveredBytes, HTTP_MIN_THROUGHPUT_BYTES_PER_SECOND * seconds)) {
            return false;
        }
        us_socket_timeout(s, seconds);
        return true;
    }
private:
    uint64_t deliveredBytes = UINT64_MAX;
};
inline bool isStatusWithoutBody(std::string_view status) {
    return utils::isStatusWithoutBody(status);
}
}

#endif // UWS_UTILITIES_H
