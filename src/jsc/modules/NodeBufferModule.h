#pragma once

#include "root.h"

#include "../bindings/JSBuffer.h"
#include "ErrorCode.h"
#include "JavaScriptCore/PageCount.h"
#include "NodeValidator.h"
#include "_NativeModule.h"
#include "wtf/SIMDUTF.h"
#include <limits>

namespace Zig {
using namespace WebCore;
using namespace JSC;

// TODO: Add DOMJIT fast path
JSC_DEFINE_HOST_FUNCTION(jsBufferConstructorFunction_isUtf8,
    (JSC::JSGlobalObject * lexicalGlobalObject,
        JSC::CallFrame* callframe))
{
    auto throwScope = DECLARE_THROW_SCOPE(lexicalGlobalObject->vm());

    auto buffer = callframe->argument(0);
    auto* bufferView = dynamicDowncast<JSC::JSArrayBufferView>(buffer);
    const char* ptr = nullptr;
    size_t byteLength = 0;
    if (bufferView) {
        if (bufferView->isDetached()) [[unlikely]] {
            throwTypeError(lexicalGlobalObject, throwScope,
                "ArrayBufferView is detached"_s);
            return {};
        }

        byteLength = bufferView->byteLength();

        if (byteLength == 0) {
            return JSValue::encode(jsBoolean(true));
        }

        ptr = reinterpret_cast<const char*>(bufferView->vector());
    } else if (auto* arrayBuffer = dynamicDowncast<JSC::JSArrayBuffer>(buffer)) {
        auto* impl = arrayBuffer->impl();

        if (!impl) {
            return JSValue::encode(jsBoolean(true));
        }

        if (impl->isDetached()) [[unlikely]] {
            return Bun::ERR::INVALID_STATE(throwScope, lexicalGlobalObject,
                "Cannot validate on a detached buffer"_s);
        }

        byteLength = impl->byteLength();

        if (byteLength == 0) {
            return JSValue::encode(jsBoolean(true));
        }

        ptr = reinterpret_cast<const char*>(impl->data());
    } else {
        Bun::throwError(lexicalGlobalObject, throwScope,
            Bun::ErrorCode::ERR_INVALID_ARG_TYPE,
            "First argument must be an ArrayBufferView"_s);
        return {};
    }

    RELEASE_AND_RETURN(throwScope, JSValue::encode(jsBoolean(simdutf::validate_utf8(ptr, byteLength))));
}

// TODO: Add DOMJIT fast path
JSC_DEFINE_HOST_FUNCTION(jsBufferConstructorFunction_isAscii,
    (JSC::JSGlobalObject * lexicalGlobalObject,
        JSC::CallFrame* callframe))
{
    auto throwScope = DECLARE_THROW_SCOPE(lexicalGlobalObject->vm());

    auto buffer = callframe->argument(0);
    auto* bufferView = dynamicDowncast<JSC::JSArrayBufferView>(buffer);
    const char* ptr = nullptr;
    size_t byteLength = 0;
    if (bufferView) {

        if (bufferView->isDetached()) [[unlikely]] {
            return Bun::ERR::INVALID_STATE(throwScope, lexicalGlobalObject,
                "Cannot validate on a detached buffer"_s);
        }

        byteLength = bufferView->byteLength();

        if (byteLength == 0) {
            return JSValue::encode(jsBoolean(true));
        }

        ptr = reinterpret_cast<const char*>(bufferView->vector());
    } else if (auto* arrayBuffer = dynamicDowncast<JSC::JSArrayBuffer>(buffer)) {
        auto* impl = arrayBuffer->impl();
        if (impl->isDetached()) [[unlikely]] {
            return Bun::ERR::INVALID_STATE(throwScope, lexicalGlobalObject,
                "Cannot validate on a detached buffer"_s);
        }

        if (!impl) {
            return JSValue::encode(jsBoolean(true));
        }

        byteLength = impl->byteLength();

        if (byteLength == 0) {
            return JSValue::encode(jsBoolean(true));
        }

        ptr = reinterpret_cast<const char*>(impl->data());
    } else {
        Bun::throwError(lexicalGlobalObject, throwScope,
            Bun::ErrorCode::ERR_INVALID_ARG_TYPE,
            "First argument must be an ArrayBufferView"_s);
        return {};
    }

    RELEASE_AND_RETURN(
        throwScope,
        JSValue::encode(jsBoolean(simdutf::validate_ascii(ptr, byteLength))));
}

BUN_DECLARE_HOST_FUNCTION(jsFunctionResolveObjectURL);

JSC_DEFINE_HOST_FUNCTION(jsFunctionNotImplemented,
    (JSGlobalObject * globalObject,
        CallFrame* callFrame))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    throwException(globalObject, scope,
        createError(globalObject, "Not implemented"_s));
    return {};
}

enum class TranscodeEncoding : uint8_t {
    ASCII,
    LATIN1,
    UTF8,
    UTF16LE,
};

static JSC::EncodedJSValue throwTranscodeError(JSC::JSGlobalObject* globalObject, JSC::ThrowScope& scope, ASCIILiteral message, ASCIILiteral code, int32_t errnoVal)
{
    auto& vm = JSC::getVM(globalObject);
    auto* error = JSC::createError(globalObject, message);
    error->putDirect(vm, JSC::Identifier::fromString(vm, "code"_s), JSC::jsString(vm, String(code)));
    error->putDirect(vm, JSC::Identifier::fromString(vm, "errno"_s), JSC::jsNumber(errnoVal));
    JSC::throwException(globalObject, scope, error);
    return {};
}

static bool parseTranscodeEncoding(JSC::JSGlobalObject* globalObject, JSC::ThrowScope& scope, JSC::JSValue value, TranscodeEncoding& out)
{
    if (value.isUndefined()) {
        out = TranscodeEncoding::UTF8;
        return true;
    }
    if (!value.isString()) {
        throwTranscodeError(globalObject, scope, "Unable to transcode Buffer [U_ILLEGAL_ARGUMENT_ERROR]"_s, "U_ILLEGAL_ARGUMENT_ERROR"_s, 1);
        return false;
    }
    auto* jsStr = value.toString(globalObject);
    RETURN_IF_EXCEPTION(scope, false);
    auto view = jsStr->view(globalObject);
    RETURN_IF_EXCEPTION(scope, false);

    if (view->isEmpty() || WTF::equalIgnoringASCIICase(view, "utf8"_s) || WTF::equalIgnoringASCIICase(view, "utf-8"_s)) {
        out = TranscodeEncoding::UTF8;
        return true;
    }
    if (WTF::equalIgnoringASCIICase(view, "ascii"_s)) {
        out = TranscodeEncoding::ASCII;
        return true;
    }
    if (WTF::equalIgnoringASCIICase(view, "latin1"_s) || WTF::equalIgnoringASCIICase(view, "binary"_s)) {
        out = TranscodeEncoding::LATIN1;
        return true;
    }
    if (WTF::equalIgnoringASCIICase(view, "ucs2"_s) || WTF::equalIgnoringASCIICase(view, "ucs-2"_s) || WTF::equalIgnoringASCIICase(view, "utf16le"_s) || WTF::equalIgnoringASCIICase(view, "utf-16le"_s)) {
        out = TranscodeEncoding::UTF16LE;
        return true;
    }

    throwTranscodeError(globalObject, scope, "Unable to transcode Buffer [U_ILLEGAL_ARGUMENT_ERROR]"_s, "U_ILLEGAL_ARGUMENT_ERROR"_s, 1);
    return false;
}

static inline char16_t readU16LE(const uint8_t* src, size_t index)
{
    return static_cast<char16_t>(static_cast<uint16_t>(src[index * 2]) | (static_cast<uint16_t>(src[index * 2 + 1]) << 8));
}

static inline bool isLeadSurrogate(char16_t ch)
{
    return ch >= 0xD800 && ch <= 0xDBFF;
}

static inline bool isTrailSurrogate(char16_t ch)
{
    return ch >= 0xDC00 && ch <= 0xDFFF;
}

static void decodeUTF8ToUTF16WithReplacement(const uint8_t* src, size_t byteLength, WTF::Vector<char16_t>& utf16)
{
    uint32_t codePoint = 0;
    uint8_t bytesNeeded = 0;
    uint8_t lowerBoundary = 0x80;
    uint8_t upperBoundary = 0xBF;

    for (size_t i = 0; i < byteLength; i++) {
        uint8_t byte = src[i];
        if (bytesNeeded == 0) {
            if (byte <= 0x7F) {
                utf16.append(static_cast<char16_t>(byte));
            } else if (byte >= 0xC2 && byte <= 0xDF) {
                bytesNeeded = 1;
                codePoint = byte & 0x1F;
            } else if (byte >= 0xE0 && byte <= 0xEF) {
                if (byte == 0xE0)
                    lowerBoundary = 0xA0;
                else if (byte == 0xED)
                    upperBoundary = 0x9F;
                bytesNeeded = 2;
                codePoint = byte & 0x0F;
            } else if (byte >= 0xF0 && byte <= 0xF4) {
                if (byte == 0xF0)
                    lowerBoundary = 0x90;
                else if (byte == 0xF4)
                    upperBoundary = 0x8F;
                bytesNeeded = 3;
                codePoint = byte & 0x07;
            } else {
                utf16.append(0xFFFD);
            }
        } else {
            if (byte < lowerBoundary || byte > upperBoundary) {
                codePoint = 0;
                bytesNeeded = 0;
                lowerBoundary = 0x80;
                upperBoundary = 0xBF;
                utf16.append(0xFFFD);
                i--;
            } else {
                lowerBoundary = 0x80;
                upperBoundary = 0xBF;
                codePoint = (codePoint << 6) | (byte & 0x3F);
                bytesNeeded--;
                if (bytesNeeded == 0) {
                    if (codePoint <= 0xFFFF) {
                        utf16.append(static_cast<char16_t>(codePoint));
                    } else {
                        codePoint -= 0x10000;
                        utf16.append(static_cast<char16_t>(0xD800 | (codePoint >> 10)));
                        utf16.append(static_cast<char16_t>(0xDC00 | (codePoint & 0x3FF)));
                    }
                    codePoint = 0;
                }
            }
        }
    }

    if (bytesNeeded > 0) {
        utf16.append(0xFFFD);
    }
}

JSC_DEFINE_HOST_FUNCTION(jsFunctionBufferTranscode,
    (JSC::JSGlobalObject * lexicalGlobalObject,
        JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto throwScope = DECLARE_THROW_SCOPE(vm);

    JSC::JSValue sourceValue = callFrame->argument(0);
    auto* sourceView = dynamicDowncast<JSC::JSUint8Array>(sourceValue);
    if (!sourceView) [[unlikely]] {
        return Bun::ERR::INVALID_ARG_TYPE_INSTANCE(throwScope, lexicalGlobalObject, "source"_s, "Buffer or Uint8Array"_s, sourceValue);
    }
    if (sourceView->isDetached()) [[unlikely]] {
        throwTypeError(lexicalGlobalObject, throwScope, "ArrayBufferView is detached"_s);
        return {};
    }

    TranscodeEncoding fromEnc;
    if (!parseTranscodeEncoding(lexicalGlobalObject, throwScope, callFrame->argument(1), fromEnc)) {
        return {};
    }

    TranscodeEncoding toEnc;
    if (!parseTranscodeEncoding(lexicalGlobalObject, throwScope, callFrame->argument(2), toEnc)) {
        return {};
    }

    size_t byteLength = sourceView->byteLength();
    if (byteLength == 0) {
        return JSValue::encode(WebCore::createEmptyBuffer(lexicalGlobalObject));
    }

    const uint8_t* src = static_cast<const uint8_t*>(sourceView->vector());

    // Direct fast paths for 8-bit source to 8-bit or UTF-16LE target
    if (fromEnc == TranscodeEncoding::LATIN1 && toEnc == TranscodeEncoding::LATIN1) {
        if (byteLength > Bun::Buffer::kMaxLength) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(byteLength, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        memcpy(buf->data(), src, byteLength);
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }

    if ((fromEnc == TranscodeEncoding::LATIN1 || fromEnc == TranscodeEncoding::ASCII) && (toEnc == TranscodeEncoding::ASCII || toEnc == TranscodeEncoding::LATIN1)) {
        if (byteLength > Bun::Buffer::kMaxLength) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(byteLength, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        uint8_t* out = static_cast<uint8_t*>(buf->data());
        for (size_t i = 0; i < byteLength; i++) {
            uint8_t b = src[i];
            out[i] = (b < 0x80) ? b : '?';
        }
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }

    if ((fromEnc == TranscodeEncoding::LATIN1 || fromEnc == TranscodeEncoding::ASCII) && toEnc == TranscodeEncoding::UTF16LE) {
        if (byteLength > Bun::Buffer::kMaxLength / 2) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(byteLength * 2, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        uint8_t* out = static_cast<uint8_t*>(buf->data());
        for (size_t i = 0; i < byteLength; i++) {
            out[i * 2] = src[i];
            out[i * 2 + 1] = 0;
        }
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }

    // All other paths decode through an intermediate UTF-16 buffer
    WTF::Vector<char16_t> utf16;
    auto tryReserveUTF16 = [&](size_t count) -> bool {
        if (count > static_cast<size_t>(std::numeric_limits<int32_t>::max()) / sizeof(char16_t)) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return false;
        }
        if (!utf16.tryReserveCapacity(count)) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return false;
        }
        return true;
    };

    switch (fromEnc) {
    case TranscodeEncoding::ASCII: {
        if (!tryReserveUTF16(byteLength))
            return {};
        for (size_t i = 0; i < byteLength; i++) {
            uint8_t b = src[i];
            utf16.append((b < 0x80) ? static_cast<char16_t>(b) : static_cast<char16_t>(0xFFFD));
        }
        break;
    }
    case TranscodeEncoding::LATIN1: {
        if (!tryReserveUTF16(byteLength))
            return {};
        for (size_t i = 0; i < byteLength; i++) {
            utf16.append(static_cast<char16_t>(src[i]));
        }
        break;
    }
    case TranscodeEncoding::UTF8: {
        if (!tryReserveUTF16(byteLength))
            return {};
        utf16.grow(byteLength);
        auto res = simdutf::convert_utf8_to_utf16le_with_errors(reinterpret_cast<const char*>(src), byteLength, utf16.begin());
        if (res.error == simdutf::SUCCESS) {
            utf16.shrink(res.count);
        } else if (toEnc == TranscodeEncoding::UTF16LE) {
            return throwTranscodeError(lexicalGlobalObject, throwScope, "Unable to transcode Buffer [U_INVALID_CHAR_FOUND]"_s, "U_INVALID_CHAR_FOUND"_s, 10);
        } else {
            utf16.shrink(0);
            decodeUTF8ToUTF16WithReplacement(src, byteLength, utf16);
        }
        break;
    }
    case TranscodeEncoding::UTF16LE: {
        if (toEnc == TranscodeEncoding::UTF8) {
            if (byteLength == 1) {
                return throwTranscodeError(lexicalGlobalObject, throwScope, "Unable to transcode Buffer [U_INVALID_CHAR_FOUND]"_s, "U_INVALID_CHAR_FOUND"_s, 10);
            }
            size_t u16Count = byteLength / 2;
            if (!tryReserveUTF16(u16Count))
                return {};
            for (size_t i = 0; i < u16Count; i++) {
                utf16.append(readU16LE(src, i));
            }
            if (!simdutf::validate_utf16le(utf16.begin(), u16Count)) {
                return throwTranscodeError(lexicalGlobalObject, throwScope, "Unable to transcode Buffer [U_INVALID_CHAR_FOUND]"_s, "U_INVALID_CHAR_FOUND"_s, 10);
            }
        } else if (toEnc == TranscodeEncoding::UTF16LE) {
            size_t u16Count = (byteLength + 1) / 2;
            if (!tryReserveUTF16(u16Count))
                return {};
            size_t pairs = byteLength / 2;
            for (size_t i = 0; i < pairs; i++) {
                char16_t ch = readU16LE(src, i);
                if (isLeadSurrogate(ch)) {
                    if (i + 1 < pairs && isTrailSurrogate(readU16LE(src, i + 1))) {
                        utf16.append(ch);
                        utf16.append(readU16LE(src, i + 1));
                        i++;
                    } else {
                        utf16.append(0xFFFD);
                    }
                } else if (isTrailSurrogate(ch)) {
                    utf16.append(0xFFFD);
                } else {
                    utf16.append(ch);
                }
            }
            if (byteLength % 2 != 0) {
                utf16.append(0xFFFD);
            }
        } else {
            size_t u16Count = byteLength / 2;
            if (!tryReserveUTF16(u16Count))
                return {};
            for (size_t i = 0; i < u16Count; i++) {
                utf16.append(readU16LE(src, i));
            }
        }
        break;
    }
    }

    // Encode from UTF-16 to target encoding
    switch (toEnc) {
    case TranscodeEncoding::UTF16LE: {
        size_t outBytes = utf16.size() * 2;
        if (outBytes == 0) {
            return JSValue::encode(WebCore::createEmptyBuffer(lexicalGlobalObject));
        }
        if (outBytes > Bun::Buffer::kMaxLength) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(outBytes, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        memcpy(buf->data(), utf16.begin(), outBytes);
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }
    case TranscodeEncoding::UTF8: {
        size_t outBytes = simdutf::utf8_length_from_utf16le(utf16.begin(), utf16.size());
        if (outBytes == 0) {
            return JSValue::encode(WebCore::createEmptyBuffer(lexicalGlobalObject));
        }
        if (outBytes > Bun::Buffer::kMaxLength) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(outBytes, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        (void)simdutf::convert_utf16le_to_utf8(utf16.begin(), utf16.size(), reinterpret_cast<char*>(buf->data()));
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }
    case TranscodeEncoding::ASCII:
    case TranscodeEncoding::LATIN1: {
        size_t outBytes = 0;
        size_t len = utf16.size();
        for (size_t i = 0; i < len; i++) {
            char16_t ch = utf16[i];
            if (isLeadSurrogate(ch) && i + 1 < len && isTrailSurrogate(utf16[i + 1])) {
                i++;
            }
            outBytes++;
        }
        if (outBytes == 0) {
            return JSValue::encode(WebCore::createEmptyBuffer(lexicalGlobalObject));
        }
        if (outBytes > Bun::Buffer::kMaxLength) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        auto buf = JSC::ArrayBuffer::tryCreateUninitialized(outBytes, 1);
        if (!buf) {
            JSC::throwOutOfMemoryError(lexicalGlobalObject, throwScope);
            return {};
        }
        uint8_t* out = static_cast<uint8_t*>(buf->data());
        size_t outIdx = 0;
        uint16_t maxChar = (toEnc == TranscodeEncoding::ASCII) ? 0x7F : 0xFF;
        for (size_t i = 0; i < len; i++) {
            char16_t ch = utf16[i];
            if (isLeadSurrogate(ch) && i + 1 < len && isTrailSurrogate(utf16[i + 1])) {
                out[outIdx++] = '?';
                i++;
            } else {
                out[outIdx++] = (ch <= maxChar) ? static_cast<uint8_t>(ch) : '?';
            }
        }
        return JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, buf.releaseNonNull()));
    }
    }

    RELEASE_ASSERT_NOT_REACHED();
}

JSC_DEFINE_CUSTOM_GETTER(jsGetter_INSPECT_MAX_BYTES, (JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue, PropertyName propertyName))
{
    auto globalObject = static_cast<Zig::GlobalObject*>(lexicalGlobalObject);
    return JSValue::encode(jsNumber(globalObject->INSPECT_MAX_BYTES));
}

JSC_DEFINE_CUSTOM_SETTER(jsSetter_INSPECT_MAX_BYTES, (JSGlobalObject * lexicalGlobalObject, JSC::EncodedJSValue thisValue, JSC::EncodedJSValue value, PropertyName propertyName))
{
    auto globalObject = static_cast<Zig::GlobalObject*>(lexicalGlobalObject);
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto val = JSValue::decode(value);
    Bun::V::validateNumber(scope, globalObject, val, jsString(vm, String("INSPECT_MAX_BYTES"_s)), jsNumber(0), jsUndefined());
    RETURN_IF_EXCEPTION(scope, {});
    globalObject->INSPECT_MAX_BYTES = val.asNumber();
    return JSValue::encode(jsUndefined());
}

DEFINE_NATIVE_MODULE(NodeBuffer)
{
    INIT_NATIVE_MODULE(12);
    auto scope = DECLARE_THROW_SCOPE(vm);

    put(JSC::Identifier::fromString(vm, "Buffer"_s), globalObject->JSBufferConstructor());

    auto* slowBuffer = JSC::JSFunction::create(vm, globalObject, 0, "SlowBuffer"_s, WebCore::constructSlowBuffer, ImplementationVisibility::Public, NoIntrinsic, WebCore::constructSlowBuffer);
    slowBuffer->putDirect(vm, vm.propertyNames->prototype, globalObject->JSBufferPrototype(), JSC::PropertyAttribute::ReadOnly | JSC::PropertyAttribute::DontEnum | JSC::PropertyAttribute::DontDelete);
    put(JSC::Identifier::fromString(vm, "SlowBuffer"_s), slowBuffer);
    auto blobIdent = JSC::Identifier::fromString(vm, "Blob"_s);

    JSValue blobValue = globalObject->JSBlobConstructor();
    put(blobIdent, blobValue);

    put(JSC::Identifier::fromString(vm, "File"_s), globalObject->JSDOMFileConstructor());

    {
        auto name = Identifier::fromString(vm, "INSPECT_MAX_BYTES"_s);
        auto value = JSC::CustomGetterSetter::create(vm, jsGetter_INSPECT_MAX_BYTES, jsSetter_INSPECT_MAX_BYTES);
        auto attributes = PropertyAttribute::DontDelete | PropertyAttribute::CustomAccessor;
        defaultObject->putDirectCustomAccessor(vm, name, value, (unsigned)attributes);
        exportNames.append(name);
        // We cannot assign a custom getter/setter to ESM exports.
        exportValues.append(jsNumber(defaultGlobalObject(lexicalGlobalObject)->INSPECT_MAX_BYTES));
        __NATIVE_MODULE_ASSERT_INCR;
    }

    put(JSC::Identifier::fromString(vm, "kMaxLength"_s), JSC::jsNumber(Bun::Buffer::kMaxLength));
    put(JSC::Identifier::fromString(vm, "kStringMaxLength"_s), JSC::jsNumber(Bun::Buffer::kStringMaxLength));

    JSC::JSObject* constants = JSC::constructEmptyObject(lexicalGlobalObject, globalObject->objectPrototype(), 2);
    constants->putDirect(vm, JSC::Identifier::fromString(vm, "MAX_LENGTH"_s), JSC::jsNumber(Bun::Buffer::MAX_LENGTH));
    constants->putDirect(vm, JSC::Identifier::fromString(vm, "MAX_STRING_LENGTH"_s), JSC::jsNumber(Bun::Buffer::MAX_STRING_LENGTH));

    put(JSC::Identifier::fromString(vm, "constants"_s), constants);

    JSC::Identifier atobI = JSC::Identifier::fromString(vm, "atob"_s);
    JSC::JSValue atobV = lexicalGlobalObject->get(globalObject, PropertyName(atobI));
    RETURN_IF_EXCEPTION(scope, );

    JSC::Identifier btoaI = JSC::Identifier::fromString(vm, "btoa"_s);
    JSC::JSValue btoaV = lexicalGlobalObject->get(globalObject, PropertyName(btoaI));
    RETURN_IF_EXCEPTION(scope, );

    put(atobI, atobV);
    put(btoaI, btoaV);

    auto* transcode = JSC::JSFunction::create(vm, globalObject, 3, "transcode"_s, jsFunctionBufferTranscode, ImplementationVisibility::Public, NoIntrinsic);

    put(JSC::Identifier::fromString(vm, "transcode"_s), transcode);

    auto* resolveObjectURL = JSC::JSFunction::create(vm, globalObject, 1, "resolveObjectURL"_s, jsFunctionResolveObjectURL, ImplementationVisibility::Public, NoIntrinsic);

    put(JSC::Identifier::fromString(vm, "resolveObjectURL"_s), resolveObjectURL);

    put(JSC::Identifier::fromString(vm, "isAscii"_s), JSC::JSFunction::create(vm, globalObject, 1, "isAscii"_s, jsBufferConstructorFunction_isAscii, ImplementationVisibility::Public, NoIntrinsic));

    put(JSC::Identifier::fromString(vm, "isUtf8"_s), JSC::JSFunction::create(vm, globalObject, 1, "isUtf8"_s, jsBufferConstructorFunction_isUtf8, ImplementationVisibility::Public, NoIntrinsic));
}

} // namespace Zig
