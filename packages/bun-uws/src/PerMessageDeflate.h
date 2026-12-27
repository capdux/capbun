/*
 * Authored by Alex Hultman, 2018-2021.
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

/* This standalone module implements deflate / inflate streams */

#ifndef UWS_PERMESSAGEDEFLATE_H
#define UWS_PERMESSAGEDEFLATE_H

#define UWS_USE_LIBDEFLATE 1

#include <cstdint>
#include <cstdlib>
#include <cstring>

/* We always define these options no matter if ZLIB is enabled or not */
namespace uWS {
    /* Compressor mode is 8 lowest bits where HIGH4(windowBits), LOW4(memLevel).
     * Decompressor mode is 8 highest bits LOW4(windowBits).
     * If compressor or decompressor bits are 1, then they are shared.
     * If everything is just simply 0, then everything is disabled. */
    enum CompressOptions : uint16_t {
        /* These are not actual compression options */
        _COMPRESSOR_MASK = 0x00FF,
        _DECOMPRESSOR_MASK = 0x0F00,
        /* Disabled, shared, shared are "special" values */
        DISABLED = 0,
        SHARED_COMPRESSOR = 1,
        SHARED_DECOMPRESSOR = 1 << 8,
        /* Highest 4 bits describe decompressor */
        DEDICATED_DECOMPRESSOR_32KB = 15 << 8,
        DEDICATED_DECOMPRESSOR_16KB = 14 << 8,
        DEDICATED_DECOMPRESSOR_8KB = 13 << 8,
        DEDICATED_DECOMPRESSOR_4KB = 12 << 8,
        DEDICATED_DECOMPRESSOR_2KB = 11 << 8,
        DEDICATED_DECOMPRESSOR_1KB = 10 << 8,
        DEDICATED_DECOMPRESSOR_512B = 9 << 8,
        /* Same as 32kb */
        DEDICATED_DECOMPRESSOR = 15 << 8,

        /* Lowest 8 bit describe compressor */
        DEDICATED_COMPRESSOR_3KB = 9 << 4 | 1,
        DEDICATED_COMPRESSOR_4KB = 9 << 4 | 2,
        DEDICATED_COMPRESSOR_8KB = 10 << 4 | 3,
        DEDICATED_COMPRESSOR_16KB = 11 << 4 | 4,
        DEDICATED_COMPRESSOR_32KB = 12 << 4 | 5,
        DEDICATED_COMPRESSOR_64KB = 13 << 4 | 6,
        DEDICATED_COMPRESSOR_128KB = 14 << 4 | 7,
        DEDICATED_COMPRESSOR_256KB = 15 << 4 | 8,
        /* Same as 256kb */
        DEDICATED_COMPRESSOR = 15 << 4 | 8
    };
}

#if !defined(UWS_NO_ZLIB) && !defined(UWS_MOCK_ZLIB)
#include <zlib.h>
#endif

#include <string>
#include <optional>

#ifdef UWS_USE_LIBDEFLATE
#include "libdeflate.h"
#include <cstring>
#endif

namespace uWS {

struct FallibleBuffer {
    char *ptr = nullptr;
    size_t len = 0;
    size_t cap = 0;

    FallibleBuffer() = default;
    ~FallibleBuffer() {
        free(ptr);
    }
    FallibleBuffer(const FallibleBuffer &) = delete;
    FallibleBuffer &operator=(const FallibleBuffer &) = delete;

    size_t length() const { return len; }
    char *data() { return ptr; }
    const char *data() const { return ptr; }

    void clear() {
        len = 0;
    }

    bool reserve(size_t needed) {
        if (needed <= cap) {
            return true;
        }
        size_t doubled = (cap <= SIZE_MAX / 2) ? cap * 2 : needed;
        size_t newCap = doubled > needed ? doubled : needed;
        char *newPtr = (char *) realloc(ptr, newCap);
        if (!newPtr && newCap > needed) {
            newCap = needed;
            newPtr = (char *) realloc(ptr, newCap);
        }
        if (!newPtr) {
            return false;
        }
        ptr = newPtr;
        cap = newCap;
        return true;
    }

    bool append(const char *src, size_t n) {
        if (n == 0) {
            return true;
        }
        if (len > SIZE_MAX - n) {
            return false;
        }
        if (!reserve(len + n)) {
            return false;
        }
        memcpy(ptr + len, src, n);
        len += n;
        return true;
    }

    bool resize(size_t newLen) {
        if (!reserve(newLen)) {
            return false;
        }
        len = newLen;
        return true;
    }
};

/* Do not compile this module if we don't want it */
#if defined(UWS_NO_ZLIB) || defined(UWS_MOCK_ZLIB)
struct ZlibContext {};
struct InflationStream {
    std::optional<std::string_view> inflate(ZlibContext * /*zlibContext*/, std::string_view compressed, size_t maxPayloadLength, bool /*reset*/, bool * /*tooBig*/ = nullptr, bool * /*oom*/ = nullptr, bool /*hasPadding*/ = true) {
        return compressed.substr(0, std::min(maxPayloadLength, compressed.length()));
    }
    InflationStream(CompressOptions /*compressOptions*/) {
    }
};
struct DeflationStream {
    std::string_view deflate(ZlibContext * /*zlibContext*/, std::string_view raw, bool /*reset*/) {
        return raw;
    }
    DeflationStream(CompressOptions /*compressOptions*/) {
    }
};
#else

#define LARGE_BUFFER_SIZE 1024 * 16 // todo: fix this

struct ZlibContext {
    /* Any returned data is valid until next same-class call.
     * We need to have two classes to allow inflation followed
     * by many deflations without modifying the inflation */
    std::string dynamicDeflationBuffer;
    FallibleBuffer dynamicInflationBuffer;
    char *deflationBuffer;
    char *inflationBuffer;

#ifdef UWS_USE_LIBDEFLATE
    libdeflate_decompressor *decompressor;
    libdeflate_compressor *compressor;
#endif

    ZlibContext() {
        deflationBuffer = (char *) malloc(LARGE_BUFFER_SIZE);
        inflationBuffer = (char *) malloc(LARGE_BUFFER_SIZE);

#ifdef UWS_USE_LIBDEFLATE
        decompressor = libdeflate_alloc_decompressor();
        compressor = libdeflate_alloc_compressor(6);
#endif
    }

    ~ZlibContext() {
        free(deflationBuffer);
        free(inflationBuffer);

#ifdef UWS_USE_LIBDEFLATE
        libdeflate_free_decompressor(decompressor);
        libdeflate_free_compressor(compressor);
#endif
    }
};

struct DeflationStream {
    z_stream deflationStream = {};
#ifdef UWS_USE_LIBDEFLATE
    unsigned char reset_buffer[4096 + 1];
#endif

    DeflationStream(CompressOptions compressOptions) {

        /* Sliding inflator should be about 44kb by default, less than compressor */

        /* Memory usage is given by 2 ^ (windowBits + 2) + 2 ^ (memLevel + 9) */
        int windowBits = -(int) ((compressOptions & _COMPRESSOR_MASK) >> 4), memLevel = compressOptions & 0xF;
        if (windowBits == -8) {
            windowBits = -9;
        }

        //printf("windowBits: %d, memLevel: %d\n", windowBits, memLevel);

        deflateInit2(&deflationStream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, windowBits, memLevel, Z_DEFAULT_STRATEGY);
    }

    /* Deflate and optionally reset. You must not deflate an empty string. */
    std::string_view deflate(ZlibContext *zlibContext, std::string_view raw, bool reset) {
        /* Snapshot input so concurrent writes to SharedArrayBuffer / MAP_SHARED mmap
         * cannot mutate data mid-compression and cause out-of-bounds reads/writes. */
        std::string snapshot(raw.data(), raw.length());
        std::string_view safeRaw(snapshot);

        /* Odd place to clear this one, fix */
        zlibContext->dynamicDeflationBuffer.clear();

        deflationStream.next_in = (Bytef *) safeRaw.data();
        deflationStream.avail_in = (unsigned int) safeRaw.length();

        /* This buffer size has to be at least 6 bytes for Z_SYNC_FLUSH to work */
        const int DEFLATE_OUTPUT_CHUNK = LARGE_BUFFER_SIZE;

        int err;
        do {
            deflationStream.next_out = (Bytef *) zlibContext->deflationBuffer;
            deflationStream.avail_out = DEFLATE_OUTPUT_CHUNK;

            err = ::deflate(&deflationStream, Z_SYNC_FLUSH);
            if (Z_OK == err && deflationStream.avail_out == 0) {
                zlibContext->dynamicDeflationBuffer.append(zlibContext->deflationBuffer, DEFLATE_OUTPUT_CHUNK - deflationStream.avail_out);
                continue;
            } else {
                break;
            }
        } while (true);

        /* This must not change avail_out */
        if (reset) {
            deflateReset(&deflationStream);
        }

        if (zlibContext->dynamicDeflationBuffer.length()) {
            zlibContext->dynamicDeflationBuffer.append(zlibContext->deflationBuffer, DEFLATE_OUTPUT_CHUNK - deflationStream.avail_out);

            return std::string_view((char *) zlibContext->dynamicDeflationBuffer.data(), zlibContext->dynamicDeflationBuffer.length() - 4);
        }

        /* Note: We will get an interger overflow resulting in heap buffer overflow if Z_BUF_ERROR is returned
         * from passing 0 as avail_in. Therefore we must not deflate an empty string */
        size_t out_len = DEFLATE_OUTPUT_CHUNK - deflationStream.avail_out;
        return {
            zlibContext->deflationBuffer,
            out_len >= 4 ? out_len - 4 : 0
        };
    }

    ~DeflationStream() {
        deflateEnd(&deflationStream);
    }
};

struct InflationStream {
    z_stream inflationStream = {};
#ifdef UWS_USE_LIBDEFLATE
    char buf[4096];
#endif

    InflationStream(CompressOptions compressOptions) {
        /* Inflation windowBits are the top 8 bits of the 16 bit compressOptions */
        inflateInit2(&inflationStream, -(compressOptions >> 8));
    }

    ~InflationStream() {
        inflateEnd(&inflationStream);
    }

    /* Zero length inflates are possible and valid */
    std::optional<std::string_view> inflate(ZlibContext *zlibContext, std::string_view compressed, size_t maxPayloadLength, bool reset, bool *tooBig = nullptr, bool *oom = nullptr, bool hasPadding = true) {

#ifdef UWS_USE_LIBDEFLATE
        /* The libdeflate fast path is stateless: it cannot resolve back-references into a
         * previous message's sliding window, and whatever it inflates never reaches the zlib
         * stream's window. Both are only correct without context takeover, i.e. when reset is set. */
        if (reset && hasPadding) {
            /* Try fast path first */
            size_t written = 0;

            /* We have to pad 9 bytes and restore those bytes when done since 9 is more than 6 of next WebSocket message */
            char tmp[9];
            memcpy(tmp, (char *) compressed.data() + compressed.length(), 9);
            memcpy((char *) compressed.data() + compressed.length(), "\x00\x00\xff\xff\x01\x00\x00\xff\xff", 9);
            libdeflate_result res = libdeflate_deflate_decompress(zlibContext->decompressor, compressed.data(), compressed.length() + 9, buf, 4096, &written);
            memcpy((char *) compressed.data() + compressed.length(), tmp, 9);

            if (res == 0) {
                /* Fast path wins */
                if (written > maxPayloadLength) {
                    if (tooBig) *tooBig = true;
                    return std::nullopt;
                }
                return std::string_view(buf, written);
            }
        }
#endif

        unsigned char tail[4] = {0x00, 0x00, 0xff, 0xff};
        char *tailLocation = nullptr;
        char preTailBytes[4];
        if (hasPadding) {
            /* Save off the bytes we're about to overwrite */
            tailLocation = (char *) compressed.data() + compressed.length();
            memcpy(preTailBytes, tailLocation, 4);

            /* Append tail to chunk */
            memcpy(tailLocation, tail, 4);
            compressed = {compressed.data(), compressed.length() + 4};
        }

        /* We clear this one here, could be done better */
        zlibContext->dynamicInflationBuffer.clear();

        inflationStream.next_in = (Bytef *) compressed.data();
        inflationStream.avail_in = (unsigned int) compressed.length();

        int err;
        bool allocFailed = false;
        bool fedTail = hasPadding;
        bool resetOut = true;
        do {
            if (resetOut) {
                inflationStream.next_out = (Bytef *) zlibContext->inflationBuffer;
                inflationStream.avail_out = LARGE_BUFFER_SIZE;
            }
            resetOut = true;

            err = ::inflate(&inflationStream, Z_SYNC_FLUSH);
            if ((err == Z_OK || err == Z_BUF_ERROR) && !fedTail && inflationStream.avail_in == 0 && inflationStream.avail_out > 0) {
                fedTail = true;
                inflationStream.next_in = tail;
                inflationStream.avail_in = sizeof(tail);
                resetOut = false;
                continue;
            }
            if ((err == Z_OK || err == Z_STREAM_END) && inflationStream.avail_out) {
                break;
            }

            if (!zlibContext->dynamicInflationBuffer.append(zlibContext->inflationBuffer, LARGE_BUFFER_SIZE - inflationStream.avail_out)) {
                allocFailed = true;
                break;
            }
            if (!fedTail && inflationStream.avail_in == 0 && err != Z_STREAM_END) {
                fedTail = true;
                inflationStream.next_in = tail;
                inflationStream.avail_in = sizeof(tail);
            }

        } while (!resetOut || (inflationStream.avail_out == 0 && zlibContext->dynamicInflationBuffer.length() <= maxPayloadLength));

        if (reset || err == Z_STREAM_END) {
            inflateReset(&inflationStream);
        }

        /* Restore the bytes we used for the tail */
        if (hasPadding) {
            memcpy(tailLocation, preTailBytes, 4);
        }

        if (allocFailed) {
            if (oom) *oom = true;
            return std::nullopt;
        }

        if ((err != Z_BUF_ERROR && err != Z_OK && err != Z_STREAM_END) || zlibContext->dynamicInflationBuffer.length() > maxPayloadLength) {
            if (tooBig && zlibContext->dynamicInflationBuffer.length() > maxPayloadLength) {
                *tooBig = true;
            }
            return std::nullopt;
        }

        if (zlibContext->dynamicInflationBuffer.length()) {
            if (!zlibContext->dynamicInflationBuffer.append(zlibContext->inflationBuffer, LARGE_BUFFER_SIZE - inflationStream.avail_out)) {
                if (oom) *oom = true;
                return std::nullopt;
            }

            /* Let's be strict about the max size */
            if (zlibContext->dynamicInflationBuffer.length() > maxPayloadLength) {
                if (tooBig) *tooBig = true;
                return std::nullopt;
            }

            return std::string_view(zlibContext->dynamicInflationBuffer.data(), zlibContext->dynamicInflationBuffer.length());
        }

        /* Let's be strict about the max size */
        if ((LARGE_BUFFER_SIZE - inflationStream.avail_out) > maxPayloadLength) {
            if (tooBig) *tooBig = true;
            return std::nullopt;
        }

        return std::string_view(zlibContext->inflationBuffer, LARGE_BUFFER_SIZE - inflationStream.avail_out);
    }

};

#endif

}

#endif // UWS_PERMESSAGEDEFLATE_H
