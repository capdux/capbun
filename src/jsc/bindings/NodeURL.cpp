#include "NodeURL.h"
#include "wtf/URLParser.h"
#include <unicode/uidna.h>

extern "C" size_t Bun__stringSyntheticAllocationLimit;

namespace Bun {

constexpr static size_t uidnaHostnameBufferLength = 2048;
constexpr static int allowedNameToASCIIErrors = UIDNA_ERROR_EMPTY_LABEL | UIDNA_ERROR_LABEL_TOO_LONG | UIDNA_ERROR_DOMAIN_NAME_TOO_LONG | UIDNA_ERROR_LEADING_HYPHEN | UIDNA_ERROR_TRAILING_HYPHEN | UIDNA_ERROR_HYPHEN_3_4;

static int32_t uidnaNameToASCII16(WTF::String& domain, char16_t* hostnameBuffer, size_t bufferCap)
{
    if (domain.is8Bit())
        domain.convertTo16Bit();
    auto encoder = &WTF::URLParser::internationalDomainNameTranscoder();
    UErrorCode error = U_ZERO_ERROR;
    UIDNAInfo processingDetails = UIDNA_INFO_INITIALIZER;
    const auto span = domain.span16();
    int32_t numCharactersConverted = uidna_nameToASCII(encoder, span.data(), span.size(), hostnameBuffer, static_cast<int32_t>(bufferCap), &processingDetails, &error);
    if (U_SUCCESS(error) && !(processingDetails.errors & ~allowedNameToASCIIErrors) && numCharactersConverted > 0)
        return numCharactersConverted;
    return -1;
}

extern "C" int32_t Bun__uidnaNameToASCII(const uint8_t* input, size_t inputLen, uint8_t* output, size_t outputCap)
{
    if (!input || inputLen == 0 || inputLen > uidnaHostnameBufferLength)
        return -1;
    auto domain = WTF::String::fromUTF8(std::span<const uint8_t>(input, inputLen));
    if (domain.isNull() || domain.length() > uidnaHostnameBufferLength)
        return -1;
    if (domain.containsOnlyASCII()) {
        if (domain.length() > outputCap)
            return -1;
        for (size_t i = 0; i < domain.length(); ++i)
            output[i] = static_cast<uint8_t>(domain[i]);
        return static_cast<int32_t>(domain.length());
    }
    char16_t hostnameBuffer[uidnaHostnameBufferLength];
    int32_t numCharactersConverted = uidnaNameToASCII16(domain, hostnameBuffer, uidnaHostnameBufferLength);
    if (numCharactersConverted <= 0 || static_cast<size_t>(numCharactersConverted) > outputCap)
        return -1;
    for (int32_t i = 0; i < numCharactersConverted; ++i)
        output[i] = static_cast<uint8_t>(hostnameBuffer[i]);
    return numCharactersConverted;
}

JSC_DEFINE_HOST_FUNCTION(jsDomainToASCIIPure, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (callFrame->argumentCount() < 1) {
        throwTypeError(globalObject, scope, "domainToASCII needs 1 argument"_s);
        return {};
    }

    auto arg0 = callFrame->argument(0);
    auto domain = arg0.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    if (domain.isNull() || domain.length() > uidnaHostnameBufferLength)
        return JSC::JSValue::encode(jsEmptyString(vm));

    if (domain.containsOnlyASCII()) {
        if (arg0.isString())
            return JSC::JSValue::encode(arg0);
        return JSC::JSValue::encode(JSC::jsString(vm, domain));
    }

    char16_t hostnameBuffer[uidnaHostnameBufferLength];
    int32_t numCharactersConverted = uidnaNameToASCII16(domain, hostnameBuffer, uidnaHostnameBufferLength);
    if (numCharactersConverted > 0) {
        return JSC::JSValue::encode(JSC::jsString(vm, WTF::String(std::span { hostnameBuffer, static_cast<unsigned int>(numCharactersConverted) })));
    }
    return JSC::JSValue::encode(jsEmptyString(vm));
}

JSC_DEFINE_HOST_FUNCTION(jsDomainToASCII, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (callFrame->argumentCount() < 1) {
        throwTypeError(globalObject, scope, "domainToASCII needs 1 argument"_s);
        return {};
    }

    auto arg0 = callFrame->argument(0);
    auto domain = arg0.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    if (domain.isNull())
        return JSC::JSValue::encode(jsEmptyString(vm));

    // https://url.spec.whatwg.org/#forbidden-host-code-point
    if (
        domain.contains(0x0000) || // U+0000 NULL
        domain.contains(0x0009) || // U+0009 TAB
        domain.contains(0x000A) || // U+000A LF
        domain.contains(0x000D) || // U+000D CR
        domain.contains(0x0020) || // U+0020 SPACE
        domain.contains(0x0023) || // U+0023 (#)
        domain.contains(0x002F) || // U+002F (/)
        domain.contains(0x003A) || // U+003A (:)
        domain.contains(0x003C) || // U+003C (<)
        domain.contains(0x003E) || // U+003E (>)
        domain.contains(0x003F) || // U+003F (?)
        domain.contains(0x0040) || // U+0040 (@)
        domain.contains(0x005B) || // U+005B ([)
        domain.contains(0x005C) || // U+005C (\)
        domain.contains(0x005D) || // U+005D (])
        domain.contains(0x005E) || // U+005E (^)
        domain.contains(0x007C) // // U+007C (|).
    )
        return JSC::JSValue::encode(jsEmptyString(vm));

    constexpr static size_t hostnameBufferLength = 2048;
    if (domain.length() > hostnameBufferLength)
        return JSC::JSValue::encode(jsEmptyString(vm));

    if (domain.containsOnlyASCII()) {
        if (arg0.isString())
            return JSC::JSValue::encode(arg0);
        return JSC::JSValue::encode(JSC::jsString(vm, domain));
    }
    if (domain.is8Bit())
        domain.convertTo16Bit();

    constexpr static int allowedNameToASCIIErrors = UIDNA_ERROR_EMPTY_LABEL | UIDNA_ERROR_LABEL_TOO_LONG | UIDNA_ERROR_DOMAIN_NAME_TOO_LONG | UIDNA_ERROR_LEADING_HYPHEN | UIDNA_ERROR_TRAILING_HYPHEN | UIDNA_ERROR_HYPHEN_3_4;

    auto encoder = &WTF::URLParser::internationalDomainNameTranscoder();
    char16_t hostnameBuffer[hostnameBufferLength];
    UErrorCode error = U_ZERO_ERROR;
    UIDNAInfo processingDetails = UIDNA_INFO_INITIALIZER;
    const auto span = domain.span16();
    int32_t numCharactersConverted = uidna_nameToASCII(encoder, span.data(), span.size(), hostnameBuffer, hostnameBufferLength, &processingDetails, &error);

    if (U_SUCCESS(error) && !(processingDetails.errors & ~allowedNameToASCIIErrors) && numCharactersConverted) {
        return JSC::JSValue::encode(JSC::jsString(vm, WTF::String(std::span { hostnameBuffer, static_cast<unsigned int>(numCharactersConverted) })));
    }
    return JSC::JSValue::encode(jsEmptyString(vm));
}

JSC_DEFINE_HOST_FUNCTION(jsDomainToUnicode, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (callFrame->argumentCount() < 1) {
        throwTypeError(globalObject, scope, "domainToUnicode needs 1 argument"_s);
        return {};
    }

    auto arg0 = callFrame->argument(0);
    auto domain = arg0.toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    if (domain.isNull())
        return JSC::JSValue::encode(jsEmptyString(vm));

    // https://url.spec.whatwg.org/#forbidden-host-code-point
    if (
        domain.contains(0x0000) || // U+0000 NULL
        domain.contains(0x0009) || // U+0009 TAB
        domain.contains(0x000A) || // U+000A LF
        domain.contains(0x000D) || // U+000D CR
        domain.contains(0x0020) || // U+0020 SPACE
        domain.contains(0x0023) || // U+0023 (#)
        domain.contains(0x002F) || // U+002F (/)
        domain.contains(0x003A) || // U+003A (:)
        domain.contains(0x003C) || // U+003C (<)
        domain.contains(0x003E) || // U+003E (>)
        domain.contains(0x003F) || // U+003F (?)
        domain.contains(0x0040) || // U+0040 (@)
        domain.contains(0x005B) || // U+005B ([)
        domain.contains(0x005C) || // U+005C (\)
        domain.contains(0x005D) || // U+005D (])
        domain.contains(0x005E) || // U+005E (^)
        domain.contains(0x007C) // // U+007C (|).
    )
        return JSC::JSValue::encode(jsEmptyString(vm));

    if (!domain.is8Bit()) {
        // this function is only for undoing punycode so its okay if utf-16 text makes it out unchanged.
        if (arg0.isString())
            return JSC::JSValue::encode(arg0);
        return JSC::JSValue::encode(JSC::jsString(vm, domain));
    }

    domain.convertTo16Bit();

    constexpr static int allowedNameToUnicodeErrors = UIDNA_ERROR_EMPTY_LABEL | UIDNA_ERROR_LABEL_TOO_LONG | UIDNA_ERROR_DOMAIN_NAME_TOO_LONG | UIDNA_ERROR_LEADING_HYPHEN | UIDNA_ERROR_TRAILING_HYPHEN | UIDNA_ERROR_HYPHEN_3_4;
    constexpr static int hostnameBufferLength = 2048;

    auto encoder = &WTF::URLParser::internationalDomainNameTranscoder();
    char16_t hostnameBuffer[hostnameBufferLength];
    UErrorCode error = U_ZERO_ERROR;
    UIDNAInfo processingDetails = UIDNA_INFO_INITIALIZER;

    const auto span = domain.span16();

    int32_t numCharactersConverted = uidna_nameToUnicode(encoder, span.data(), span.size(), hostnameBuffer, hostnameBufferLength, &processingDetails, &error);

    if (error == U_BUFFER_OVERFLOW_ERROR && numCharactersConverted > 0) {
        if (static_cast<size_t>(numCharactersConverted) * sizeof(char16_t) > Bun__stringSyntheticAllocationLimit) {
            JSC::throwOutOfMemoryError(globalObject, scope);
            return {};
        }
        WTF::Vector<char16_t> dynamicBuffer;
        if (!dynamicBuffer.tryGrow(static_cast<size_t>(numCharactersConverted))) {
            JSC::throwOutOfMemoryError(globalObject, scope);
            return {};
        }
        error = U_ZERO_ERROR;
        processingDetails = UIDNA_INFO_INITIALIZER;
        numCharactersConverted = uidna_nameToUnicode(encoder, span.data(), span.size(), dynamicBuffer.mutableSpan().data(), numCharactersConverted, &processingDetails, &error);
        if (U_SUCCESS(error) && !(processingDetails.errors & ~allowedNameToUnicodeErrors) && numCharactersConverted) {
            return JSC::JSValue::encode(JSC::jsString(vm, WTF::String(dynamicBuffer.span().first(static_cast<size_t>(numCharactersConverted)))));
        }
        return JSC::JSValue::encode(jsEmptyString(vm));
    }

    if (U_SUCCESS(error) && !(processingDetails.errors & ~allowedNameToUnicodeErrors) && numCharactersConverted) {
        return JSC::JSValue::encode(JSC::jsString(vm, WTF::String(std::span { hostnameBuffer, static_cast<unsigned int>(numCharactersConverted) })));
    }
    return JSC::JSValue::encode(jsEmptyString(vm));
}

JSC::JSValue createNodeURLBinding(Zig::GlobalObject* globalObject)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto binding = constructEmptyArray(globalObject, nullptr, 2);
    RETURN_IF_EXCEPTION(scope, {});
    ASSERT(binding);
    auto domainToAsciiFunction = JSC::JSFunction::create(vm, globalObject, 1, "domainToAscii"_s, jsDomainToASCII, ImplementationVisibility::Public);
    ASSERT(domainToAsciiFunction);
    auto domainToUnicodeFunction = JSC::JSFunction::create(vm, globalObject, 1, "domainToUnicode"_s, jsDomainToUnicode, ImplementationVisibility::Public);
    ASSERT(domainToUnicodeFunction);
    binding->putByIndexInline(
        globalObject,
        (unsigned)0,
        domainToAsciiFunction,
        false);
    binding->putByIndexInline(
        globalObject,
        (unsigned)1,
        domainToUnicodeFunction,
        false);
    return binding;
}

} // namespace Bun
