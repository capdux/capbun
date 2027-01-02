#include "config.h"

#include "JavaScriptCore/JSObject.h"
#include "JavaScriptCore/ObjectConstructor.h"
#include "JavaScriptCore/ArrayConstructor.h"
#include "libusockets.h"

#include "ZigGlobalObject.h"
#include "ErrorCode.h"
#include "openssl/base.h"
#include "openssl/bio.h"
#include "openssl/ssl.h"
#include "openssl/x509.h"
#include "openssl/pkcs12.h"
#include "openssl/pem.h"
#include "openssl/err.h"
#include "CryptoUtil.h"
#include "../../packages/bun-usockets/src/crypto/root_certs_header.h"

namespace Bun {

using namespace JSC;

JSC_DEFINE_HOST_FUNCTION(getBundledRootCertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    VM& vm = globalObject->vm();

    struct us_cert_string_t* out;
    auto size = us_raw_root_certs(&out);
    if (size < 0) {
        return JSValue::encode(jsUndefined());
    }
    auto rootCertificates = JSC::JSArray::create(vm, globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous), size);
    for (auto i = 0; i < size; i++) {
        auto raw = out[i];
        auto str = WTF::String::fromUTF8(std::span { raw.str, raw.len });
        rootCertificates->putDirectIndex(globalObject, i, JSC::jsString(vm, str));
    }

    return JSValue::encode(JSC::objectConstructorFreeze(globalObject, rootCertificates));
}

JSC_DEFINE_HOST_FUNCTION(loadExtraCACertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    us_get_root_extra_cert_instances();
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(getExtraCACertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    VM& vm = globalObject->vm();

    STACK_OF(X509)* root_extra_cert_instances = us_get_root_extra_cert_instances();

    auto size = sk_X509_num(root_extra_cert_instances);
    if (size < 0) size = 0; // root_extra_cert_instances is nullptr

    JSC::MarkedArgumentBuffer args;
    for (auto i = 0; i < size; i++) {
        BIO* bio = BIO_new(BIO_s_mem());
        if (!bio) {
            throwOutOfMemoryError(globalObject, scope);
            return {};
        }

        if (PEM_write_bio_X509(bio, sk_X509_value(root_extra_cert_instances, i)) != 1) {
            BIO_free(bio);
            return throwError(globalObject, scope, ErrorCode::ERR_CRYPTO_OPERATION_FAILED, "X509 to PEM conversion"_str);
        }

        char* bioData = nullptr;
        long bioLen = BIO_get_mem_data(bio, &bioData);
        if (bioLen <= 0 || !bioData) {
            BIO_free(bio);
            return throwError(globalObject, scope, ErrorCode::ERR_CRYPTO_OPERATION_FAILED, "Reading PEM data"_str);
        }

        auto str = WTF::String::fromUTF8(std::span { bioData, static_cast<size_t>(bioLen) });
        args.append(JSC::jsString(vm, str));
        BIO_free(bio);
    }

    if (args.hasOverflowed()) {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    auto rootCertificates = JSC::constructArray(globalObject, static_cast<JSC::ArrayAllocationProfile*>(nullptr), args);
    RETURN_IF_EXCEPTION(scope, {});

    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::objectConstructorFreeze(globalObject, rootCertificates)));
}

JSC_DEFINE_HOST_FUNCTION(getSystemCACertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    VM& vm = globalObject->vm();

    STACK_OF(X509)* root_system_cert_instances = us_get_root_system_cert_instances();

    auto size = sk_X509_num(root_system_cert_instances);
    if (size < 0) size = 0; // root_system_cert_instances is nullptr

    JSC::MarkedArgumentBuffer args;
    for (auto i = 0; i < size; i++) {
        BIO* bio = BIO_new(BIO_s_mem());
        if (!bio) {
            throwOutOfMemoryError(globalObject, scope);
            return {};
        }
        X509* cert = sk_X509_value(root_system_cert_instances, i);
        if (!cert) {
            BIO_free(bio);
            continue;
        }
        if (!PEM_write_bio_X509(bio, cert)) {
            BIO_free(bio);
            continue;
        }

        char* bioData;
        long bioLen = BIO_get_mem_data(bio, &bioData);
        if (bioLen <= 0) {
            BIO_free(bio);
            continue;
        }

        auto str = WTF::String::fromUTF8(std::span { bioData, static_cast<size_t>(bioLen) });
        args.append(JSC::jsString(vm, str));
        BIO_free(bio);
    }

    if (args.hasOverflowed()) {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    auto rootCertificates = JSC::constructArray(globalObject, static_cast<JSC::ArrayAllocationProfile*>(nullptr), args);
    RETURN_IF_EXCEPTION(scope, {});

    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::objectConstructorFreeze(globalObject, rootCertificates)));
}

JSC_DEFINE_HOST_FUNCTION(getOpenSSLDefaultCertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame*))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    STACK_OF(X509)* certs = us_get_openssl_default_certs();
    JSC::MarkedArgumentBuffer args;
    if (certs) {
        for (size_t i = 0; i < sk_X509_num(certs); i++) {
            X509* cert = sk_X509_value(certs, i);
            BIO* bio = BIO_new(BIO_s_mem());
            if (!bio) {
                sk_X509_pop_free(certs, X509_free);
                throwOutOfMemoryError(globalObject, scope);
                return {};
            }
            if (PEM_write_bio_X509(bio, cert) != 1) {
                BIO_free(bio);
                continue;
            }
            BUF_MEM* mem = nullptr;
            BIO_get_mem_ptr(bio, &mem);
            if (mem && mem->data && mem->length > 0) {
                args.append(JSC::jsString(vm, WTF::String::fromUTF8(std::span<const char>(mem->data, mem->length))));
            }
            BIO_free(bio);
        }
        sk_X509_pop_free(certs, X509_free);
    }

    if (args.hasOverflowed()) [[unlikely]] {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    auto* result = JSC::constructArray(globalObject, static_cast<JSC::ArrayAllocationProfile*>(nullptr), args);
    RETURN_IF_EXCEPTION(scope, {});
    RELEASE_AND_RETURN(scope, JSValue::encode(JSC::objectConstructorFreeze(globalObject, result)));
}

extern "C" JSC::EncodedJSValue Bun__getTLSDefaultCiphers(JSC::JSGlobalObject* globalObject, JSC::CallFrame* callFrame);
extern "C" JSC::EncodedJSValue Bun__setTLSDefaultCiphers(JSC::JSGlobalObject* globalObject, JSC::CallFrame* callFrame);
extern "C" void Bun__setTLSDefaultCA(JSC::JSGlobalObject* globalObject, const char* const* certs, const size_t* lens, size_t count, int has_override);

JSC_DEFINE_HOST_FUNCTION(getDefaultCiphers, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return Bun__getTLSDefaultCiphers(globalObject, callFrame);
}

JSC_DEFINE_HOST_FUNCTION(getCiphers, (JSC::JSGlobalObject * globalObject, JSC::CallFrame*))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    const size_t count = SSL_get_all_cipher_names(nullptr, 0);
    std::vector<const char*> rawNames(count);
    const size_t actual = SSL_get_all_cipher_names(rawNames.data(), count);

    WTF::Vector<std::string> cipherNames;
    cipherNames.reserveInitialCapacity(actual);
    for (size_t i = 0; i < actual; ++i) {
        const char* name = rawNames[i];
        if (!name || strcmp(name, "(NONE)") == 0) continue;
        std::string lower(name);
        for (char& ch : lower) {
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        }
        cipherNames.append(WTF::move(lower));
    }
    std::sort(cipherNames.begin(), cipherNames.end());
    cipherNames.shrink(std::unique(cipherNames.begin(), cipherNames.end()) - cipherNames.begin());

    JSC::MarkedArgumentBuffer args;
    for (const auto& name : cipherNames) {
        args.append(JSC::jsString(vm, WTF::String::fromUTF8(name)));
    }
    if (args.hasOverflowed()) [[unlikely]] {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }
    auto* result = JSC::constructArray(globalObject, static_cast<JSC::ArrayAllocationProfile*>(nullptr), args);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(result);
}

JSC_DEFINE_HOST_FUNCTION(setDefaultCiphers, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    return Bun__setTLSDefaultCiphers(globalObject, callFrame);
}

JSC_DEFINE_HOST_FUNCTION(setDefaultCACertificates, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSValue arg = callFrame->argument(0);
    if (arg.isUndefined()) {
        Bun__setTLSDefaultCA(globalObject, nullptr, nullptr, 0, 0);
        return JSValue::encode(jsUndefined());
    }
    auto* arr = dynamicDowncast<JSC::JSArray>(arg);
    if (!arr) {
        Bun__setTLSDefaultCA(globalObject, nullptr, nullptr, 0, 0);
        return JSValue::encode(jsUndefined());
    }
    unsigned len = arr->length();
    std::vector<std::string> owned;
    std::vector<const char*> ptrs;
    std::vector<size_t> sizes;
    owned.reserve(len);
    ptrs.reserve(len);
    sizes.reserve(len);
    for (unsigned i = 0; i < len; i++) {
        JSC::JSValue item = arr->getIndex(globalObject, i);
        RETURN_IF_EXCEPTION(scope, {});
        if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(item)) {
            ptrs.push_back(reinterpret_cast<const char*>(view->vector()));
            sizes.push_back(view->byteLength());
        } else {
            auto s = item.toWTFString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            auto utf8 = WTF::makeUTF8CString(s);
            owned.emplace_back(utf8.legacyCStringPointer(), utf8.length());
            ptrs.push_back(owned.back().data());
            sizes.push_back(owned.back().size());
        }
    }
    Bun__setTLSDefaultCA(globalObject, ptrs.data(), sizes.data(), ptrs.size(), 1);
    return JSValue::encode(jsUndefined());
}

// (hash: ArrayBufferView, maxNotBefore?: number, maxNotAfter?: number) => void, where hash is the SHA-256 of a DER SubjectPublicKeyInfo.
JSC_DEFINE_HOST_FUNCTION(addBlockedSPKIForTesting, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    size_t argc = callFrame->argumentCount();
    if (argc != 1 && argc != 3) return ERR::INVALID_ARG_TYPE(scope, globalObject, "Expected (hash) or (hash, maxNotBefore, maxNotAfter)"_s);
    auto* hash = dynamicDowncast<JSC::JSArrayBufferView>(callFrame->argument(0));
    if (!hash) return ERR::INVALID_ARG_TYPE(scope, globalObject, "SPKI hash must be a buffer"_s);
    if (hash->byteLength() != SHA256_DIGEST_LENGTH) return ERR::OUT_OF_RANGE(scope, globalObject, "SPKI hash must be 32 bytes"_s);
    if (argc == 1) {
        us_add_blocked_spki_for_testing(static_cast<const uint8_t*>(hash->vector()), 0, 0, 0);
    } else {
        JSC::JSValue nbVal = callFrame->argument(1);
        JSC::JSValue naVal = callFrame->argument(2);
        if (!nbVal.isNumber() || !naVal.isNumber()) return ERR::INVALID_ARG_TYPE(scope, globalObject, "Timestamps must be integer numbers"_s);
        double nb = nbVal.asNumber();
        double na = naVal.asNumber();
        if (!std::isfinite(nb) || std::trunc(nb) != nb || !std::isfinite(na) || std::trunc(na) != na)
            return ERR::INVALID_ARG_TYPE(scope, globalObject, "Timestamps must be integer numbers"_s);
        us_add_blocked_spki_for_testing(static_cast<const uint8_t*>(hash->vector()), static_cast<int64_t>(nb), static_cast<int64_t>(na), 1);
    }
    return JSValue::encode(jsUndefined());
}

JSC_DEFINE_HOST_FUNCTION(clearBlockedSPKIsForTesting, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    us_clear_blocked_spkis_for_testing();
    return JSValue::encode(jsUndefined());
}

static WTF::String bioToWTFString(BIO* bio)
{
    char* data = nullptr;
    long len = BIO_get_mem_data(bio, &data);
    if (!data || len <= 0) return WTF::String();
    return WTF::String::fromUTF8(std::span { data, static_cast<size_t>(len) });
}

JSC_DEFINE_HOST_FUNCTION(parsePFX, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSValue pfxVal = callFrame->argument(0);
    JSValue passVal = callFrame->argument(1);

    std::span<const uint8_t> bytes;
    UTF8CString strStorage;
    if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(pfxVal)) {
        if (view->isDetached()) {
            return ERR::INVALID_ARG_TYPE(scope, globalObject, "pfx buffer is detached"_s);
        }
        bytes = std::span { static_cast<const uint8_t*>(view->vector()), view->byteLength() };
    } else if (auto* ab = dynamicDowncast<JSC::JSArrayBuffer>(pfxVal)) {
        auto* impl = ab->impl();
        if (!impl || impl->isDetached()) {
            return ERR::INVALID_ARG_TYPE(scope, globalObject, "pfx buffer is detached"_s);
        }
        bytes = std::span { static_cast<const uint8_t*>(impl->data()), impl->byteLength() };
    } else if (pfxVal.isString()) {
        auto pfxStr = pfxVal.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        strStorage = WTF::makeUTF8CString(pfxStr);
        bytes = std::span { reinterpret_cast<const uint8_t*>(strStorage.data()), strStorage.length() };
    } else {
        return ERR::INVALID_ARG_TYPE(scope, globalObject, "pfx must be a Buffer, TypedArray, ArrayBuffer, or string"_s);
    }

    UTF8CString passStorage;
    const char* password = nullptr;
    if (!passVal.isUndefinedOrNull()) {
        auto passStr = passVal.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        passStorage = WTF::makeUTF8CString(passStr);
        password = passStorage.legacyCStringPointer();
    }

    const uint8_t* ptr = bytes.data();
    PKCS12* p12 = d2i_PKCS12(nullptr, &ptr, bytes.size());
    if (!p12) {
        ERR_clear_error();
        return throwVMTypeError(globalObject, scope, "Unable to parse PFX/PKCS12 data"_s);
    }

    EVP_PKEY* pkey = nullptr;
    X509* cert = nullptr;
    STACK_OF(X509)* ca = nullptr;
    int ok = PKCS12_parse(p12, password, &pkey, &cert, &ca);
    PKCS12_free(p12);
    if (ok != 1) {
        unsigned long err = ERR_get_error();
        ERR_clear_error();
        const char* reason = err ? ERR_reason_error_string(err) : nullptr;
        return throwVMError(globalObject, scope, createError(globalObject, reason ? WTF::String::fromUTF8(reason) : "Unable to parse PFX/PKCS12"_s));
    }

    auto* result = JSC::constructEmptyObject(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    if (pkey) {
        BIO* bio = BIO_new(BIO_s_mem());
        if (bio && PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1) {
            result->putDirect(vm, Identifier::fromString(vm, "key"_s), JSC::jsString(vm, bioToWTFString(bio)));
        }
        if (bio) BIO_free(bio);
        EVP_PKEY_free(pkey);
    }

    if (cert) {
        BIO* bio = BIO_new(BIO_s_mem());
        if (bio && PEM_write_bio_X509(bio, cert) == 1) {
            result->putDirect(vm, Identifier::fromString(vm, "cert"_s), JSC::jsString(vm, bioToWTFString(bio)));
        }
        if (bio) BIO_free(bio);
        X509_free(cert);
    }

    if (ca) {
        size_t n = sk_X509_num(ca);
        auto* caArray = JSC::constructEmptyArray(globalObject, nullptr, n);
        RETURN_IF_EXCEPTION(scope, {});
        for (size_t i = 0; i < n; i++) {
            X509* c = sk_X509_value(ca, i);
            BIO* bio = BIO_new(BIO_s_mem());
            if (bio && c && PEM_write_bio_X509(bio, c) == 1) {
                caArray->putDirectIndex(globalObject, i, JSC::jsString(vm, bioToWTFString(bio)));
            }
            if (bio) BIO_free(bio);
        }
        result->putDirect(vm, Identifier::fromString(vm, "ca"_s), caArray);
        sk_X509_pop_free(ca, X509_free);
    }

    return JSValue::encode(result);
}

JSC_DEFINE_HOST_FUNCTION(validateCACertificate, (JSC::JSGlobalObject * globalObject, JSC::CallFrame* callFrame))
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    ERR_clear_error();

    auto pem = callFrame->argument(0).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    auto utf8 = WTF::makeUTF8CString(pem);

    BIO* bio = BIO_new_mem_buf(utf8.legacyCStringPointer(), utf8.length());
    if (!bio) {
        throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    X509* cert = PEM_read_bio_X509_AUX(bio, nullptr, [](char*, int, int, void*) -> int { return 0; }, nullptr);
    BIO_free(bio);
    if (!cert) {
        uint32_t err = ERR_peek_last_error();
        ERR_clear_error();
        throwCryptoError(globalObject, scope, err);
        return {};
    }
    X509_free(cert);
    return JSValue::encode(jsUndefined());
}

} // namespace Bun
