#include "CryptoDhJob.h"
#include "NodeValidator.h"
#include "JSKeyObject.h"
#include "ErrorCode.h"

using namespace JSC;
using namespace ncrypto;

namespace Bun {

extern "C" void Bun__DhJobCtx__deinit(DhJobCtx* ctx)
{
    ctx->deinit();
}
void DhJobCtx::deinit()
{
    delete this;
}

extern "C" void Bun__DhJobCtx__runTask(DhJobCtx* ctx, JSGlobalObject* globalObject)
{
    ctx->runTask(globalObject);
}
void DhJobCtx::runTask(JSGlobalObject* globalObject)
{
    // A failed derive must not leave its OpenSSL errors on the thread's error queue, where a
    // later unrelated operation would pick them up.
    ncrypto::ClearErrorOnReturn clearErrorOnReturn;

    auto dp = DHPointer::stateless(m_privateKey->asymmetricKey, m_publicKey->asymmetricKey);
    if (!dp) {
        return;
    }

    WTF::Vector<uint8_t> result;
    if (!result.tryGrow(dp.size())) {
        return;
    }

    m_result = ByteSource::allocated(dp.release());
}

extern "C" void Bun__DhJobCtx__runFromJS(DhJobCtx* ctx, JSGlobalObject* globalObject, EncodedJSValue callback)
{
    ctx->runFromJS(globalObject, JSValue::decode(callback));
}
void DhJobCtx::runFromJS(JSGlobalObject* lexicalGlobalObject, JSValue callback)
{
    VM& vm = lexicalGlobalObject->vm();
    ThrowScope scope = DECLARE_THROW_SCOPE(vm);

    if (!m_result) {
        // Same message as the synchronous path so callers observe identical errors either way.
        JSObject* err = createError(lexicalGlobalObject, ErrorCode::ERR_CRYPTO_OPERATION_FAILED, "diffieHellman operation failed"_s);
        Bun__EventLoop__runCallback1(lexicalGlobalObject, JSValue::encode(callback), JSValue::encode(jsUndefined()), JSValue::encode(err));
        return;
    }

    JSValue result = WebCore::createBuffer(lexicalGlobalObject, m_result.span());

    Bun__EventLoop__runCallback2(
        lexicalGlobalObject,
        JSValue::encode(callback),
        JSValue::encode(jsUndefined()),
        JSValue::encode(jsNull()),
        JSValue::encode(result));
}

extern "C" DhJob* Bun__DhJob__create(JSGlobalObject* globalObject, DhJobCtx* ctx, EncodedJSValue callback);
DhJob* DhJob::create(JSGlobalObject* globalObject, DhJobCtx&& ctx, JSValue callback)
{
    DhJobCtx* ctxCopy = new DhJobCtx(WTF::move(ctx));
    return Bun__DhJob__create(globalObject, ctxCopy, JSValue::encode(callback));
}

extern "C" void Bun__DhJob__schedule(DhJob* job);
void DhJob::schedule()
{
    Bun__DhJob__schedule(this);
}

extern "C" void Bun__DhJob__createAndSchedule(JSGlobalObject* globalObject, DhJobCtx* ctx, EncodedJSValue callback);
void DhJob::createAndSchedule(JSGlobalObject* globalObject, DhJobCtx&& ctx, JSValue callback)
{
    DhJobCtx* ctxCopy = new DhJobCtx(WTF::move(ctx));
    Bun__DhJob__createAndSchedule(globalObject, ctxCopy, JSValue::encode(callback));
}

std::optional<DhJobCtx> DhJobCtx::fromJS(JSGlobalObject* globalObject, ThrowScope& scope, JSC::JSObject* options)
{
    VM& vm = globalObject->vm();

    JSValue privateKeyValue = options->get(globalObject, Identifier::fromString(vm, "privateKey"_s));
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    JSValue publicKeyValue = options->get(globalObject, Identifier::fromString(vm, "publicKey"_s));
    RETURN_IF_EXCEPTION(scope, std::nullopt);

    if (privateKeyValue.isNull()) {
        ERR::INVALID_ARG_VALUE(scope, globalObject, "options.privateKey"_s, privateKeyValue);
        return std::nullopt;
    }

    if (publicKeyValue.isNull()) {
        ERR::INVALID_ARG_VALUE(scope, globalObject, "options.publicKey"_s, publicKeyValue);
        return std::nullopt;
    }

    auto resolveKey = [&](JSValue keyValue, CryptoKeyType keyType, ASCIILiteral argName) -> KeyObject {
        auto prepareResult = keyType == CryptoKeyType::Private
            ? KeyObject::preparePrivateKey(globalObject, scope, keyValue, argName)
            : KeyObject::preparePublicOrPrivateKey(globalObject, scope, keyValue, argName);
        RETURN_IF_EXCEPTION(scope, {});

        ClearErrorOnReturn clearError;
        if (prepareResult.keyData) {
            return KeyObject::create(keyType, WTF::move(*prepareResult.keyData));
        }

        return KeyObject::getPublicOrPrivateKey(
            globalObject,
            scope,
            prepareResult.keyDataView,
            keyType,
            prepareResult.formatType,
            prepareResult.encodingType,
            prepareResult.cipher,
            WTF::move(prepareResult.passphrase));
    };

    KeyObject privateKey = resolveKey(privateKeyValue, CryptoKeyType::Private, "options.privateKey"_s);
    RETURN_IF_EXCEPTION(scope, std::nullopt);

    KeyObject publicKey = resolveKey(publicKeyValue, CryptoKeyType::Public, "options.publicKey"_s);
    RETURN_IF_EXCEPTION(scope, std::nullopt);

    static constexpr auto supportedKeyTypes = std::to_array<int>({ EVP_PKEY_DH,
        EVP_PKEY_EC,
        EVP_PKEY_X448,
        EVP_PKEY_X25519 });

    int privateKeyType = privateKey.asymmetricKey().id();
    int publicKeyType = publicKey.asymmetricKey().id();

    if (privateKeyType != publicKeyType || std::ranges::find(supportedKeyTypes, privateKeyType) == supportedKeyTypes.end()) {
        auto keyTypeName = [](int id) -> ASCIILiteral {
            switch (id) {
            case EVP_PKEY_RSA:
                return "rsa"_s;
            case EVP_PKEY_RSA_PSS:
                return "rsa-pss"_s;
            case EVP_PKEY_DSA:
                return "dsa"_s;
            case EVP_PKEY_DH:
                return "dh"_s;
            case EVP_PKEY_EC:
                return "ec"_s;
            case EVP_PKEY_ED25519:
                return "ed25519"_s;
            case EVP_PKEY_ED448:
                return "ed448"_s;
            case EVP_PKEY_X25519:
                return "x25519"_s;
            case EVP_PKEY_X448:
                return "x448"_s;
            default:
                return "unknown"_s;
            }
        };
        auto message = makeString("Incompatible key types for Diffie-Hellman: "_s, keyTypeName(privateKeyType), " and "_s, keyTypeName(publicKeyType));
        scope.throwException(globalObject, createError(globalObject, ErrorCode::ERR_CRYPTO_INCOMPATIBLE_KEY, message));
        return std::nullopt;
    }

    return DhJobCtx(privateKey.data(), publicKey.data());
}

JSC_DEFINE_HOST_FUNCTION(jsDiffieHellman, (JSGlobalObject * lexicalGlobalObject, CallFrame* callFrame))
{
    auto& vm = lexicalGlobalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSValue optionsValue = callFrame->argument(0);
    V::validateObject(scope, lexicalGlobalObject, optionsValue, "options"_s);
    RETURN_IF_EXCEPTION(scope, {});
    JSObject* options = optionsValue.getObject();

    JSValue callbackValue = callFrame->argument(1);
    if (!callbackValue.isUndefined()) {
        V::validateFunction(scope, lexicalGlobalObject, callbackValue, "callback"_s);
        RETURN_IF_EXCEPTION(scope, {});
    }

    std::optional<DhJobCtx> ctx = DhJobCtx::fromJS(lexicalGlobalObject, scope, options);
    EXCEPTION_ASSERT(ctx.has_value() == !scope.exception());
    RETURN_IF_EXCEPTION(scope, {});

    if (!callbackValue.isUndefined()) {
        DhJob::createAndSchedule(lexicalGlobalObject, WTF::move(*ctx), callbackValue);
        return JSValue::encode(jsUndefined());
    }

    ctx->runTask(lexicalGlobalObject);

    if (!ctx->m_result) {
        return ERR::CRYPTO_OPERATION_FAILED(scope, lexicalGlobalObject, "diffieHellman operation failed"_s);
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(WebCore::createBuffer(lexicalGlobalObject, ctx->m_result.span())));
}

} // namespace Bun
