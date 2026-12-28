/*
 * Copyright (C) 2016 Canon Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted, provided that the following conditions
 * are required to be met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 * 3.  Neither the name of Canon Inc. nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY CANON INC. AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL CANON INC. AND ITS CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "FetchHeaders.h"
#include "HTTPHeaderNames.h"

#include "HTTPParsers.h"
#include "StringSizeLimit.h"
#include "wtf/DebugHeap.h"

namespace WebCore {

DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(FetchHeaders);

// https://fetch.spec.whatwg.org/#concept-headers-remove-privileged-no-cors-request-headers
static void removePrivilegedNoCORSRequestHeaders(HTTPHeaderMap& headers)
{
    headers.remove(HTTPHeaderName::Range);
}

static ExceptionOr<bool> canWriteHeader(const HTTPHeaderName name, const String& value, const String& combinedValue, FetchHeaders::Guard guard)
{
    ASSERT(value.isEmpty() || (!isHTTPSpace(value[0]) && !isHTTPSpace(value[value.length() - 1])));
    if (!isValidHTTPHeaderValue((value)))
        return Exception { TypeError, makeString("Header '"_s, httpHeaderNameString(name), "' has invalid value"_s) };
    if (guard == FetchHeaders::Guard::Immutable)
        return Exception { TypeError, "Headers object's guard is 'immutable'"_s };
    return true;
}

static ExceptionOr<bool> canWriteHeader(const String& name, const String& value, const String& combinedValue, FetchHeaders::Guard guard)
{
    if (!isValidHTTPToken(name))
        return Exception { TypeError, makeString("Invalid header name: '"_s, name, "'"_s) };
    ASSERT(value.isEmpty() || (!isHTTPSpace(value[0]) && !isHTTPSpace(value[value.length() - 1])));
    if (!isValidHTTPHeaderValue((value)))
        return Exception { TypeError, makeString("Header '"_s, name, "' has invalid value"_s) };
    if (guard == FetchHeaders::Guard::Immutable)
        return Exception { TypeError, "Headers object's guard is 'immutable'"_s };
    return true;
}

static ExceptionOr<void> appendToHeaderMap(const String& name, const String& value, HTTPHeaderMap& headers, FetchHeaders::Guard guard)
{
    String normalizedValue = value.trim(isHTTPSpace);
    String combinedTemp;
    const String* valueToSet = &normalizedValue;
    HTTPHeaderName headerName;
    if (findHTTPHeaderName(name, headerName)) {
        auto index = headers.indexOf(headerName);

        if (headerName != HTTPHeaderName::SetCookie) {
            if (index.isValid()) {
                auto existing = headers.getIndex(index);
                if (headerName == HTTPHeaderName::Cookie) {
                    combinedTemp = tryMakeString(existing, "; "_s, normalizedValue);
                } else {
                    combinedTemp = tryMakeString(existing, ", "_s, normalizedValue);
                }
                if (combinedTemp.isNull() || Bun::exceedsStringLimit(combinedTemp.length())) [[unlikely]]
                    return Exception { OutOfMemoryError };
                valueToSet = &combinedTemp;
            }
        }

        auto canWriteResult = canWriteHeader(headerName, normalizedValue, *valueToSet, guard);

        if (canWriteResult.hasException())
            return canWriteResult.releaseException();
        if (!canWriteResult.releaseReturnValue())
            return {};

        if (headerName != HTTPHeaderName::SetCookie) {
            if (!headers.setIndex(index, *valueToSet))
                headers.set(headerName, *valueToSet);
        } else if (!headers.tryAddSetCookie(normalizedValue)) [[unlikely]] {
            return Exception { OutOfMemoryError };
        }

        return {};
    }
    auto index = headers.indexOf(name);
    if (index.isValid()) {
        combinedTemp = tryMakeString(headers.getIndex(index), ", "_s, normalizedValue);
        if (combinedTemp.isNull() || Bun::exceedsStringLimit(combinedTemp.length())) [[unlikely]]
            return Exception { OutOfMemoryError };
        valueToSet = &combinedTemp;
    }
    auto canWriteResult = canWriteHeader(name, normalizedValue, *valueToSet, guard);
    if (canWriteResult.hasException())
        return canWriteResult.releaseException();
    if (!canWriteResult.releaseReturnValue())
        return {};

    if (!headers.setIndex(index, *valueToSet))
        headers.set(name, *valueToSet);

    // if (guard == FetchHeaders::Guard::RequestNoCors)
    //     removePrivilegedNoCORSRequestHeaders(headers);

    return {};
}

static ExceptionOr<void> appendToHeaderMap(const HTTPHeaderMap::HTTPHeaderMapConstIterator::KeyValue& header, HTTPHeaderMap& headers, FetchHeaders::Guard guard)
{
    String normalizedValue = header.value.trim(isHTTPSpace);
    auto canWriteResult = canWriteHeader(header.key, normalizedValue, header.value, guard);
    if (canWriteResult.hasException())
        return canWriteResult.releaseException();
    if (!canWriteResult.releaseReturnValue())
        return {};
    if (header.keyAsHTTPHeaderName)
        headers.add(header.keyAsHTTPHeaderName.value(), header.value);
    else
        headers.add(header.key, header.value);

    return {};
}

// https://fetch.spec.whatwg.org/#concept-headers-fill
static ExceptionOr<void> fillHeaderMap(HTTPHeaderMap& headers, const FetchHeaders::Init& headersInit, FetchHeaders::Guard guard, bool (*shouldStop)(void*) = nullptr, void* shouldStopContext = nullptr)
{
    if (std::holds_alternative<Vector<Vector<String>>>(headersInit)) {
        auto& sequence = std::get<Vector<Vector<String>>>(headersInit);
        for (auto& header : sequence) {
            if (shouldStop && shouldStop(shouldStopContext)) [[unlikely]]
                return Exception { AbortError };
            if (header.size() != 2)
                return Exception { TypeError, "Header sub-sequence must contain exactly two items"_s };
            auto result = appendToHeaderMap(header[0], header[1], headers, guard);
            if (result.hasException())
                return result.releaseException();
        }
    } else {
        auto& record = std::get<Vector<KeyValuePair<String, String>>>(headersInit);
        for (auto& header : record) {
            if (shouldStop && shouldStop(shouldStopContext)) [[unlikely]]
                return Exception { AbortError };
            auto result = appendToHeaderMap(header.key, header.value, headers, guard);
            if (result.hasException())
                return result.releaseException();
        }
    }

    return {};
}

ExceptionOr<Ref<FetchHeaders>> FetchHeaders::create(std::optional<Init>&& headersInit, bool (*shouldStop)(void*), void* shouldStopContext)
{
    HTTPHeaderMap headers;

    if (headersInit) {
        auto result = fillHeaderMap(headers, *headersInit, Guard::None, shouldStop, shouldStopContext);
        if (result.hasException())
            return result.releaseException();
    }

    return adoptRef(*new FetchHeaders { Guard::None, WTF::move(headers) });
}

ExceptionOr<void> FetchHeaders::fill(const Init& headerInit)
{
    return fillHeaderMap(m_headers, headerInit, m_guard);
}

ExceptionOr<void> FetchHeaders::fill(const FetchHeaders& otherHeaders)
{
    if (this->size() == 0) {
        HTTPHeaderMap headers;
        headers.commonHeaders().appendVector(otherHeaders.m_headers.commonHeaders());
        headers.uncommonHeaders().appendVector(otherHeaders.m_headers.uncommonHeaders());
        headers.getSetCookieHeaders().appendVector(otherHeaders.m_headers.getSetCookieHeaders());
        setInternalHeaders(WTF::move(headers));
        m_decodedContentEncoding = otherHeaders.m_decodedContentEncoding;
        return {};
    }

    for (auto& header : otherHeaders.m_headers) {
        auto result = appendToHeaderMap(header, m_headers, m_guard);
        if (result.hasException())
            return result.releaseException();
    }
    ++m_updateCounter;

    return {};
}

ExceptionOr<void> FetchHeaders::append(const String& name, const String& value)
{
    auto result = appendToHeaderMap(name, value, m_headers, m_guard);
    if (!result.hasException()) {
        ++m_updateCounter;
        HTTPHeaderName headerName;
        if (findHTTPHeaderName(name, headerName) && (headerName == HTTPHeaderName::ContentEncoding || headerName == HTTPHeaderName::ContentLength))
            m_decodedContentEncoding = 0;
    }
    return result;
}

// https://fetch.spec.whatwg.org/#dom-headers-delete
ExceptionOr<void> FetchHeaders::remove(const StringView name)
{
    ASSERT_WITH_MESSAGE(m_guard == FetchHeaders::Guard::None, "We don't use guards in Bun");

    HTTPHeaderName headerName;
    if (findHTTPHeaderName(name, headerName)) {
        ++m_updateCounter;
        if (headerName == HTTPHeaderName::ContentEncoding || headerName == HTTPHeaderName::ContentLength)
            m_decodedContentEncoding = 0;
        m_headers.remove(headerName);
        return {};
    }

    if (!isValidHTTPToken(name))
        return Exception { TypeError, makeString("Invalid header name: '"_s, name, "'"_s) };

    ++m_updateCounter;
    m_headers.removeUncommonHeader(name);

    return {};
}

size_t FetchHeaders::memoryCost() const
{
    return m_headers.memoryCost() + sizeof(*this);
}

ExceptionOr<String> FetchHeaders::get(const StringView name) const
{
    HTTPHeaderName headerName;
    if (findHTTPHeaderName(name, headerName)) {
        if (headerName == HTTPHeaderName::SetCookie) {
            auto joined = m_headers.tryJoinSetCookieHeaders();
            if (!joined) [[unlikely]]
                return Exception { OutOfMemoryError };
            return WTF::move(*joined);
        }
        return m_headers.get(headerName);
    }

    auto result = m_headers.get(name);
    if (result.isEmpty()) {
        if (!isValidHTTPToken(name))
            return Exception { TypeError, makeString("Invalid header name: '"_s, name, "'"_s) };
    }

    return result;
}

ExceptionOr<bool> FetchHeaders::has(const StringView name) const
{
    bool has = m_headers.contains(name);
    if (!has) {
        if (!isValidHTTPToken(name))
            return Exception { TypeError, makeString("Invalid header name: '"_s, name, "'"_s) };
    }
    return has;
}

ExceptionOr<void> FetchHeaders::set(const HTTPHeaderName name, const String& value)
{
    String normalizedValue = value.trim(isHTTPSpace);
    auto canWriteResult = canWriteHeader(name, normalizedValue, normalizedValue, m_guard);
    if (canWriteResult.hasException())
        return canWriteResult.releaseException();
    if (!canWriteResult.releaseReturnValue())
        return {};

    ++m_updateCounter;
    m_headers.set(name, normalizedValue);
    if (name == HTTPHeaderName::ContentEncoding || name == HTTPHeaderName::ContentLength)
        m_decodedContentEncoding = 0;

    if (m_guard == FetchHeaders::Guard::RequestNoCors)
        removePrivilegedNoCORSRequestHeaders(m_headers);

    return {};
}

ExceptionOr<void> FetchHeaders::set(const String& name, const String& value)
{
    String normalizedValue = value.trim(isHTTPSpace);
    auto canWriteResult = canWriteHeader(name, normalizedValue, normalizedValue, m_guard);
    if (canWriteResult.hasException())
        return canWriteResult.releaseException();
    if (!canWriteResult.releaseReturnValue())
        return {};

    ++m_updateCounter;
    m_headers.set(name, normalizedValue);
    HTTPHeaderName headerName;
    if (findHTTPHeaderName(name, headerName) && (headerName == HTTPHeaderName::ContentEncoding || headerName == HTTPHeaderName::ContentLength))
        m_decodedContentEncoding = 0;

    if (m_guard == FetchHeaders::Guard::RequestNoCors)
        removePrivilegedNoCORSRequestHeaders(m_headers);

    return {};
}

void FetchHeaders::filterAndFill(const HTTPHeaderMap& headers, Guard guard)
{
    for (auto& header : headers) {
        String normalizedValue = header.value.trim(isHTTPSpace);
        auto canWriteResult = canWriteHeader(header.key, normalizedValue, header.value, guard);
        if (canWriteResult.hasException())
            continue;
        if (!canWriteResult.releaseReturnValue())
            continue;
        if (header.keyAsHTTPHeaderName)
            m_headers.add(header.keyAsHTTPHeaderName.value(), header.value);
        else
            m_headers.add(header.key, header.value);
    }
}

// Where each known name stands among the known names when they are sorted in lowercase.
static const std::array<uint8_t, numHTTPHeaderNames>& lowercaseHeaderNameRanks()
{
    static const std::array<uint8_t, numHTTPHeaderNames> ranks = [] {
        std::array<uint8_t, numHTTPHeaderNames> sorted;
        for (unsigned i = 0; i < numHTTPHeaderNames; ++i)
            sorted[i] = i;
        std::sort(sorted.begin(), sorted.end(), [](uint8_t a, uint8_t b) {
            return WTF::codePointCompareLessThan(WTF::httpHeaderNameStringImpl(static_cast<HTTPHeaderName>(a)), WTF::httpHeaderNameStringImpl(static_cast<HTTPHeaderName>(b)));
        });
        std::array<uint8_t, numHTTPHeaderNames> result;
        for (unsigned i = 0; i < numHTTPHeaderNames; ++i)
            result[sorted[i]] = i;
        return result;
    }();
    return ranks;
}

void FetchHeaders::Iterator::collectEntries()
{
    auto& map = m_headers->m_headers;

    // Script did not ask for what fastRemove() took out, so that leaves the iterator on the name it stood on.
    uint16_t nativeRemovals = m_headers->m_nativeRemovals - m_nativeRemovals;
    if (nativeRemovals && nativeRemovals == m_headers->m_updateCounter - m_updateCounter) {
        // The old entries point at what may be gone by now. Their names are still good.
        for (auto& passed : m_entries.span().first(std::min(m_currentIndex, m_entries.size()))) {
            if (passed.name && !map.contains(*passed.name))
                --m_currentIndex;
        }
    }
    m_nativeRemovals = m_headers->m_nativeRemovals;

    m_entries.shrink(0);
    m_entries.reserveCapacity(map.size());
    m_lowercasedKeys.shrink(0);

    auto& knownName = m_lowerCaseKeys ? WTF::httpHeaderNameStringImpl : WTF::httpHeaderNameDefaultCaseStringImpl;
    for (auto& header : map.commonHeaders())
        m_entries.unsafeAppendWithoutCapacityCheck(Entry { &knownName(header.key), &header.value, header.key });
    for (auto& header : map.uncommonHeaders()) {
        const String* key = &header.key;
        if (m_lowerCaseKeys) {
            if (String lowercased = lowercaseHeaderName(header.key); lowercased.impl() != header.key.impl()) {
                // Room for all of them before the first: the entries point at its elements.
                m_lowercasedKeys.reserveCapacity(map.uncommonHeaders().size());
                m_lowercasedKeys.unsafeAppendWithoutCapacityCheck(WTF::move(lowercased));
                key = &m_lowercasedKeys.last();
            }
        }
        m_entries.unsafeAppendWithoutCapacityCheck(Entry { key, &header.value, std::nullopt });
    }
    const uint8_t* ranks = m_lowerCaseKeys ? lowercaseHeaderNameRanks().data() : nullptr;
    std::sort(m_entries.begin(), m_entries.end(), [ranks](const Entry& a, const Entry& b) {
        if (ranks && a.name && b.name)
            return ranks[static_cast<size_t>(*a.name)] < ranks[static_cast<size_t>(*b.name)];
        return WTF::codePointCompareLessThan(*a.key, *b.key);
    });
    for (auto& cookie : map.getSetCookieHeaders())
        m_entries.unsafeAppendWithoutCapacityCheck(Entry { &WTF::httpHeaderNameStringImpl(HTTPHeaderName::SetCookie), &cookie, HTTPHeaderName::SetCookie });

    m_updateCounter = m_headers->m_updateCounter;
}

const FetchHeaders::Iterator::Entry* FetchHeaders::Iterator::nextEntry()
{
    if (m_entries.isEmpty() || m_updateCounter != m_headers->m_updateCounter)
        collectEntries();

    while (m_currentIndex < m_entries.size()) {
        auto& entry = m_entries[m_currentIndex++];
        if (!entry.value->isNull())
            return &entry;
    }

    return nullptr;
}

std::optional<KeyValuePair<String, String>> FetchHeaders::Iterator::next()
{
    auto* entry = nextEntry();
    if (!entry)
        return std::nullopt;
    return KeyValuePair<String, String> { *entry->key, *entry->value };
}

FetchHeaders::Iterator::Iterator(FetchHeaders& headers, bool lowerCaseKeys = true)
    : m_headers(headers)
    , m_lowerCaseKeys(lowerCaseKeys)
{
}

} // namespace WebCore

extern "C" uint8_t Bun__FetchHeaders__getDecodedContentEncoding(WebCore::FetchHeaders* headers)
{
    return headers ? headers->decodedContentEncoding() : 0;
}

extern "C" void Bun__FetchHeaders__setDecodedContentEncoding(WebCore::FetchHeaders* headers, uint8_t encoding)
{
    if (headers)
        headers->setDecodedContentEncoding(encoding);
}
