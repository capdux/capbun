/**
 * Source code for JavaScriptCore bindings used by bind.
 *
 * This file is processed by cppbind.ts.
 *
 * @see cppbind.ts holds helpful tips on how to add and implement new bindings.
 *      Note that cppbind.ts also automatically runs some error-checking which
 *      can be disabled if necessary. Consult cppbind.ts for details.
 */
#include "root.h"
#include <unicode/utypes.h>

#include "JavaScriptCore/ErrorType.h"
#include "JavaScriptCore/TopExceptionScope.h"
#include "JavaScriptCore/Exception.h"
#include "ErrorCode+List.h"
#include "ErrorCode.h"
#include "JavaScriptCore/ThrowScope.h"

#include "JavaScriptCore/JSCast.h"
#include "JavaScriptCore/JSType.h"
#include "JavaScriptCore/NumberObject.h"
#include "JavaScriptCore/JSCJSValue.h"
#include "JavaScriptCore/JSGlobalObject.h"
#include "JavaScriptCore/JSPromiseConstructor.h"
#include "JavaScriptCore/DeleteAllCodeEffort.h"
#include "JavaScriptCore/BooleanObject.h"
#include "JSFFIFunction.h"
#include "NodeVM.h"
#include "headers.h"

#include "BunClientData.h"
#include "JavaScriptCore/SparseArrayValueMap.h"
#include "JavaScriptCore/ArrayStorage.h"
#include "BunCompiledObjectEquality.h"
#include "JavaScriptCore/ArrayConstructor.h"
#include "JavaScriptCore/BigIntConstructor.h"
#include "JavaScriptCore/BooleanConstructor.h"
#include "JavaScriptCore/DateConstructor.h"
#include "JavaScriptCore/ErrorConstructor.h"
#include "JavaScriptCore/JSArrayBufferConstructor.h"
#include "JavaScriptCore/JSTypedArrayConstructors.h"
#include "JavaScriptCore/MapConstructor.h"
#include "JavaScriptCore/NumberConstructor.h"
#include "JavaScriptCore/ObjectConstructor.h"
#include "JavaScriptCore/ObjectPrototypeInlines.h"
#include "JavaScriptCore/RegExpConstructor.h"
#include "JavaScriptCore/SetConstructor.h"
#include "JavaScriptCore/StringConstructor.h"
#include "JavaScriptCore/SymbolConstructor.h"
#include "JavaScriptCore/WeakMapConstructor.h"
#include "JavaScriptCore/WeakSetConstructor.h"
#include <JavaScriptCore/SubspaceInlines.h>
#include "JSBuffer.h"
#include "JavaScriptCore/TemporalDuration.h"
#include "JavaScriptCore/TemporalEnums.h"
#include "JavaScriptCore/TemporalInstant.h"
#include "JavaScriptCore/TemporalPlainDate.h"
#include "JavaScriptCore/TemporalPlainDateTime.h"
#include "JavaScriptCore/TemporalPlainMonthDay.h"
#include "JavaScriptCore/TemporalPlainTime.h"
#include "JavaScriptCore/TemporalPlainYearMonth.h"
#include "JavaScriptCore/TemporalZonedDateTime.h"
#include "JSCryptoKey.h"
#include "JSKeyObject.h"
#include "StructureProperties.h"
#include "GCDefferalContext.h"
#include "WebCoreJSBuiltins.h"

#include "JavaScriptCore/AggregateError.h"
#include "JavaScriptCore/ArrayBufferView.h"
#include "JavaScriptCore/BytecodeIndex.h"
#include "JavaScriptCore/CodeBlock.h"
#include "JavaScriptCore/Completion.h"
#include "JavaScriptCore/ErrorInstance.h"
#include "JavaScriptCore/ExceptionHelpers.h"
#include "JavaScriptCore/ExceptionScope.h"
#include "JavaScriptCore/FunctionConstructor.h"
#include "JavaScriptCore/HeapSnapshotBuilder.h"
#include "JavaScriptCore/Identifier.h"
#include "JavaScriptCore/IteratorOperations.h"
#include "JavaScriptCore/JSArray.h"
#include "JavaScriptCore/JSArrayBuffer.h"
#include "JavaScriptCore/JSArrayInlines.h"
#include "JavaScriptCore/JSGlobalObjectInlines.h"
#include "JavaScriptCore/JSFunction.h"
#include "JavaScriptCore/ErrorInstanceInlines.h"
#include "JavaScriptCore/BigIntObject.h"
#include "JavaScriptCore/SymbolObject.h"
#include "JavaScriptCore/JSOrderedHashTableHelper.h"

#include "JavaScriptCore/JSCallbackObject.h"
#include "JavaScriptCore/JSClassRef.h"
#include "JavaScriptCore/JSPromise.h"
#include "JavaScriptCore/JSMap.h"
#include "JavaScriptCore/JSMapIterator.h"
#include "JavaScriptCore/JSModuleLoader.h"
#include <JavaScriptCore/SourceProviderCache.h>
#include "JavaScriptCore/JSModuleRecord.h"
#include "JavaScriptCore/JSNativeStdFunction.h"
#include "JavaScriptCore/JSONObject.h"
#include "JavaScriptCore/JSObject.h"
#include "JavaScriptCore/JSSet.h"
#include "JavaScriptCore/Strong.h"
#include "JavaScriptCore/JSSetIterator.h"
#include "JavaScriptCore/JSString.h"
#include "JavaScriptCore/ProxyObject.h"
#include "JavaScriptCore/Microtask.h"
#include "JavaScriptCore/MicrotaskQueue.h"
#include "JavaScriptCore/ObjectConstructor.h"
#include "JavaScriptCore/ParserError.h"
#include "JavaScriptCore/ScriptExecutable.h"
#include "JavaScriptCore/StackFrame.h"
#include "JavaScriptCore/StackVisitor.h"
#include "JavaScriptCore/VM.h"
#include "JavaScriptCore/WasmFaultSignalHandler.h"
#include "JavaScriptCore/Watchdog.h"
#include "ZigGlobalObject.h"
#if ENABLE(AOT)
#include "BunCompiledModules.h"
#include <JavaScriptCore/AOTModuleHost.h>
#endif
#include "helpers.h"
#include "JavaScriptCore/JSObjectInlines.h"
#include "JavaScriptCore/MathCommon.h"

#include "wtf/Assertions.h"
#include "wtf/Compiler.h"
#include "wtf/HashSet.h"
#include "wtf/StackCheck.h"
#include "wtf/text/ExternalStringImpl.h"
#include "wtf/text/OrdinalNumber.h"
#include "wtf/text/StringCommon.h"
#include "wtf/text/StringImpl.h"
#include "wtf/text/StringView.h"
#include "wtf/text/WTFString.h"

#include "JavaScriptCore/FunctionPrototype.h"
#include "JSFetchHeaders.h"
#include "FetchHeaders.h"
#include "DOMURL.h"
#include "JSDOMURL.h"
#include "JSKeyObject.h"
#include "webcrypto/JSCryptoKey.h"

#include <string_view>
#include <bun-uws/src/App.h>
#include <bun-uws/src/Http3Request.h>
#include <bun-usockets/src/internal/internal.h>
#include "IDLTypes.h"
#include "JSDOMBinding.h"
#include "JSDOMConstructor.h"
#include "JSDOMConvertBase.h"
#include "JSDOMConvertBoolean.h"
#include "JSDOMConvertInterface.h"
#include "JSDOMConvertNullable.h"
#include "JSDOMConvertRecord.h"
#include "JSDOMConvertSequences.h"
#include "JSDOMConvertStrings.h"
#include "JSDOMConvertUnion.h"
#include "JSDOMExceptionHandling.h"
#include "JSDOMGlobalObjectInlines.h"
#include "JSDOMIterator.h"
#include "JSDOMOperation.h"
#include "JSDOMWrapperCache.h"

#include "wtf/text/AtomString.h"
#include "wtf/Scope.h"
#include "HTTPHeaderNames.h"
#include "JSDOMPromiseDeferred.h"
#include "JavaScriptCore/TestRunnerUtils.h"
#include "JavaScriptCore/DateInstance.h"
#include "JavaScriptCore/RegExpObject.h"
#include "JavaScriptCore/PropertyNameArray.h"
#include "webcore/JSAbortSignal.h"
#include "JSAbortAlgorithm.h"

#include "DOMFormData.h"
#include "JSDOMFormData.h"
#include "ZigGeneratedClasses.h"
#include "JavaScriptCore/JSMapInlines.h"

#include <JavaScriptCore/JSWeakMap.h>
#include "JSURLSearchParams.h"

#include "AsyncContextFrame.h"
#include "JavaScriptCore/InternalFieldTuple.h"
#include "JavaScriptCore/JSAsyncFunctionGenerator.h"
#include "JavaScriptCore/JSGenerator.h"
#include "JavaScriptCore/JSPromiseReaction.h"
#include "JavaScriptCore/FunctionExecutable.h"
#include "JavaScriptCore/FunctionCodeBlock.h"
#include "wtf/text/StringToIntegerConversion.h"

#include "JavaScriptCore/GetterSetter.h"
#include "JavaScriptCore/CustomGetterSetter.h"

#include "ErrorStackFrame.h"
#include "ErrorStackTrace.h"
#include "ObjectBindings.h"

#include <JavaScriptCore/VMInlines.h>
#include "wtf-bindings.h"

#if ASSERT_ENABLED
#include <JavaScriptCore/IntegrityInlines.h>
#endif

extern "C" size_t Bun__Feature__heap_snapshot;

#if OS(DARWIN)
#if ASSERT_ENABLED
#if !__has_feature(address_sanitizer)
#include <malloc/malloc.h>
#define IS_MALLOC_DEBUGGING_ENABLED 1
#endif
#endif
#endif

using namespace JSC;

using namespace WebCore;

typedef uint8_t ExpectFlags;

// Note: keep this in sync with Expect.Flags implementation in zig (at expect.zig)
// clang disable unused warning
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"

static constexpr int FLAG_PROMISE_RESOLVES = (1 << 0);
static constexpr int FLAG_PROMISE_REJECTS = (1 << 1);
static constexpr int FLAG_NOT = (1 << 2);

#pragma clang diagnostic pop

extern "C" bool ExpectCustomAsymmetricMatcher__execute(void* self, JSC::EncodedJSValue thisValue, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue leftValue);

enum class AsymmetricMatcherResult : uint8_t {
    PASS,
    FAIL,
    NOT_MATCHER,
};

enum class AsymmetricMatcherConstructorType : int8_t {
    exception = -1,
    none = 0,
    Symbol = 1,
    String = 2,
    Object = 3,
    Array = 4,
    BigInt = 5,
    Boolean = 6,
    Number = 7,
    Promise = 8,
    InstanceOf = 9,
};

// Ensure we instantiate the true and false variants of this function
template bool Bun__deepMatch<true>(
    JSValue objValue,
    std::set<EncodedJSValue>* seenObjProperties,
    JSValue subsetValue,
    std::set<EncodedJSValue>* seenSubsetProperties,
    JSGlobalObject* globalObject,
    ThrowScope& throwScope,
    MarkedArgumentBuffer* gcBuffer,
    bool replacePropsWithAsymmetricMatchers,
    bool isMatchingObjectContaining);

template bool Bun__deepMatch<false>(
    JSValue objValue,
    std::set<EncodedJSValue>* seenObjProperties,
    JSValue subsetValue,
    std::set<EncodedJSValue>* seenSubsetProperties,
    JSGlobalObject* globalObject,
    ThrowScope& throwScope,
    MarkedArgumentBuffer* gcBuffer,
    bool replacePropsWithAsymmetricMatchers,
    bool isMatchingObjectContaining);

extern "C" bool Expect_readFlagsAndProcessPromise(JSC::EncodedJSValue instanceValue, JSC::JSGlobalObject* globalObject, ExpectFlags* flags, JSC::EncodedJSValue* value, AsymmetricMatcherConstructorType* constructorType);

extern "C" int8_t AsymmetricMatcherConstructorType__fromJS(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue encodedValue)
{
    JSValue value = JSValue::decode(encodedValue);
    if (value.isObject()) {
        JSObject* object = value.getObject();
        auto& vm = JSC::getVM(globalObject);
        auto scope = DECLARE_THROW_SCOPE(vm);
        if (globalObject->numberObjectConstructor() == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Number);
        }

        if (globalObject->booleanObjectConstructor() == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Boolean);
        }

        auto stringConstructorValue = globalObject->stringPrototype()->getIfPropertyExists(globalObject, vm.propertyNames->constructor);
        RETURN_IF_EXCEPTION(scope, -1);
        if (stringConstructorValue == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::String);
        }

        auto symbolConstructorValue = globalObject->symbolPrototype()->getIfPropertyExists(globalObject, vm.propertyNames->constructor);
        RETURN_IF_EXCEPTION(scope, -1);
        if (symbolConstructorValue == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Symbol);
        }

        auto bigIntConstructorValue = globalObject->bigIntPrototype()->getIfPropertyExists(globalObject, vm.propertyNames->constructor);
        RETURN_IF_EXCEPTION(scope, -1);
        if (bigIntConstructorValue == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::BigInt);
        }

        JSObject* promiseConstructor = globalObject->promiseConstructor();

        if (promiseConstructor == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Promise);
        }

        JSObject* array = globalObject->arrayConstructor();

        if (array == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Array);
        }

        JSObject* obj = globalObject->objectConstructor();

        if (obj == object) {
            return static_cast<uint8_t>(AsymmetricMatcherConstructorType::Object);
        }

        return static_cast<uint8_t>(AsymmetricMatcherConstructorType::InstanceOf);
    }

    return static_cast<uint8_t>(AsymmetricMatcherConstructorType::none);
}

bool readFlagsAndProcessPromise(JSValue& instanceValue, ExpectFlags& flags, JSGlobalObject* globalObject, JSValue& value, AsymmetricMatcherConstructorType& constructorType)
{
    JSC::EncodedJSValue valueEncoded = JSValue::encode(value);
    if (Expect_readFlagsAndProcessPromise(JSValue::encode(instanceValue), globalObject, &flags, &valueEncoded, &constructorType)) {
        value = JSValue::decode(valueEncoded);
        return true;
    }
    return false;
}

AsymmetricMatcherResult matchAsymmetricMatcherAndGetFlags(JSGlobalObject* globalObject, JSValue matcherProp, JSValue otherProp, ThrowScope& throwScope, ExpectFlags& flags)
{
    if (!matcherProp.isObject()) return AsymmetricMatcherResult::NOT_MATCHER;
    JSCell* matcherPropCell = matcherProp.asCell();
    AsymmetricMatcherConstructorType constructorType = AsymmetricMatcherConstructorType::none;

    if (dynamicDowncast<JSExpectAnything>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        if (otherProp.isUndefinedOrNull()) {
            return AsymmetricMatcherResult::FAIL;
        }

        return AsymmetricMatcherResult::PASS;
    } else if (auto* expectAny = dynamicDowncast<JSExpectAny>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        JSValue constructorValue = expectAny->m_constructorValue.get();
        JSObject* constructorObject = constructorValue.getObject();

        switch (constructorType) {
        case AsymmetricMatcherConstructorType::Symbol: {
            if (otherProp.isSymbol()) {
                return AsymmetricMatcherResult::PASS;
            }
            break;
        }
        case AsymmetricMatcherConstructorType::String: {
            if (otherProp.isCell()) {
                JSCell* cell = otherProp.asCell();
                switch (cell->type()) {
                case JSC::StringType:
                case JSC::StringObjectType:
                case JSC::DerivedStringObjectType: {
                    return AsymmetricMatcherResult::PASS;
                }
                default: {
                    break;
                }
                }
            }
            break;
        }

        case AsymmetricMatcherConstructorType::BigInt: {
            if (otherProp.isBigInt()) {
                return AsymmetricMatcherResult::PASS;
            }
            break;
        }

        case AsymmetricMatcherConstructorType::Boolean: {
            if (otherProp.isBoolean()) {
                return AsymmetricMatcherResult::PASS;
            }

            if (dynamicDowncast<BooleanObject>(otherProp)) {
                return AsymmetricMatcherResult::PASS;
            }

            break;
        }

        case AsymmetricMatcherConstructorType::Number: {
            if (otherProp.isNumber()) {
                return AsymmetricMatcherResult::PASS;
            }

            if (dynamicDowncast<NumberObject>(otherProp)) {
                return AsymmetricMatcherResult::PASS;
            }

            break;
        }

        case AsymmetricMatcherConstructorType::Promise: {
            if (otherProp.isCell() && otherProp.asCell()->type() == JSPromiseType) {
                return AsymmetricMatcherResult::PASS;
            }
            break;
        }

        case AsymmetricMatcherConstructorType::Array: {
            bool isArr = JSC::isArray(globalObject, otherProp);
            RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
            if (isArr) {
                return AsymmetricMatcherResult::PASS;
            }
            break;
        }

        case AsymmetricMatcherConstructorType::Object: {
            if (otherProp.isNull() || (otherProp.isObject() && !otherProp.isCallable())) {
                return AsymmetricMatcherResult::PASS;
            }
            return AsymmetricMatcherResult::FAIL;
        }

        case AsymmetricMatcherConstructorType::InstanceOf: {
            break;
        }
        case AsymmetricMatcherConstructorType::exception:
        case AsymmetricMatcherConstructorType::none: {
            ASSERT_NOT_REACHED_WITH_MESSAGE("Invalid constructor type");
            break;
        }
        }

        bool hasInstance = constructorObject->hasInstance(globalObject, otherProp);
        RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
        if (hasInstance) {
            return AsymmetricMatcherResult::PASS;
        }

        return AsymmetricMatcherResult::FAIL;
    } else if (auto* expectStringContaining = dynamicDowncast<JSExpectStringContaining>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        JSValue expectedSubstring = expectStringContaining->m_stringValue.get();

        if (otherProp.isString()) {
            String otherString = otherProp.toWTFString(globalObject);
            RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);

            String substring = expectedSubstring.toWTFString(globalObject);
            RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);

            if (otherString.find(substring) != WTF::notFound) {
                return AsymmetricMatcherResult::PASS;
            }
        }

        return AsymmetricMatcherResult::FAIL;
    } else if (auto* expectStringMatching = dynamicDowncast<JSExpectStringMatching>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        JSValue expectedTestValue = expectStringMatching->m_testValue.get();

        if (otherProp.isString()) {
            if (expectedTestValue.isString() || (expectedTestValue.isCell() && expectedTestValue.asCell()->type() == StringObjectType)) {
                auto& vm = JSC::getVM(globalObject);
                String pattern = expectedTestValue.toWTFString(globalObject);
                RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                if (auto* regExp = JSC::RegExp::create(vm, pattern, { })) {
                    auto* regexObj = JSC::RegExpObject::create(vm, globalObject->regExpStructure(), regExp);
                    JSString* otherJSString = otherProp.toString(globalObject);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    auto matchResult = regexObj->match(globalObject, otherJSString);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    if (matchResult) {
                        return AsymmetricMatcherResult::PASS;
                    }
                }
            } else if (expectedTestValue.isCell() and expectedTestValue.asCell()->type() == RegExpObjectType) {
                if (auto* regex = dynamicDowncast<RegExpObject>(expectedTestValue)) {
                    JSString* otherString = otherProp.toString(globalObject);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    auto matchResult = regex->match(globalObject, otherString);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    if (matchResult) {
                        return AsymmetricMatcherResult::PASS;
                    }
                }
            }
        }

        return AsymmetricMatcherResult::FAIL;
    } else if (auto* expectArrayContaining = dynamicDowncast<JSExpectArrayContaining>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        JSValue expectedArrayValue = expectArrayContaining->m_arrayValue.get();

        // Note: isArray() accepts Proxy->Array, but jsDynamicCast returns null for Proxy.
        JSArray* expectedArray = dynamicDowncast<JSArray>(expectedArrayValue);
        JSArray* otherArray = dynamicDowncast<JSArray>(otherProp);
        if (expectedArray && otherArray) {
            unsigned expectedLength = expectedArray->length();
            unsigned otherLength = otherArray->length();

            // A empty array is all array's subset
            if (expectedLength == 0) {
                return AsymmetricMatcherResult::PASS;
            }

            // O(m*n) but works for now
            for (unsigned m = 0; m < expectedLength; m++) {
                JSValue expectedValue = expectedArray->getIndex(globalObject, m);
                RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                bool found = false;

                for (unsigned n = 0; n < otherLength; n++) {
                    JSValue otherValue = otherArray->getIndex(globalObject, n);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    Vector<std::pair<JSValue, JSValue>, 16> stack;
                    MarkedArgumentBuffer gcBuffer;
                    bool foundNow = Bun__deepEquals<false, true, false>(globalObject, expectedValue, otherValue, gcBuffer, stack, throwScope, true);
                    RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                    if (foundNow) {
                        found = true;
                        break;
                    }
                }

                if (!found) {
                    return AsymmetricMatcherResult::FAIL;
                }
            }

            return AsymmetricMatcherResult::PASS;
        }

        return AsymmetricMatcherResult::FAIL;
    } else if (auto* expectObjectContaining = dynamicDowncast<JSExpectObjectContaining>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        JSValue patternObject = expectObjectContaining->m_objectValue.get();
        if (patternObject.isObject()) {
            if (otherProp.isObject()) {
                // SAFETY: visited property sets are not required when
                // `enableAsymmetricMatchers` and `isMatchingObjectContaining`
                // are both true
                bool match = Bun__deepMatch<true>(otherProp, nullptr, patternObject, nullptr, globalObject, throwScope, nullptr, false, true);
                RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
                if (match) {
                    return AsymmetricMatcherResult::PASS;
                }
            }
        }

        return AsymmetricMatcherResult::FAIL;
    } else if (auto* expectCloseTo = dynamicDowncast<JSExpectCloseTo>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        if (!otherProp.isNumber()) {
            // disable the "not" flag here, because if not a number it should still return FAIL when negated
            flags = flags & ~FLAG_NOT;
            return AsymmetricMatcherResult::FAIL;
        }

        JSValue expectedValue = expectCloseTo->m_numberValue.get();
        JSValue digitsValue = expectCloseTo->m_digitsValue.get();

        double received = otherProp.toNumber(globalObject);
        RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
        double expected = expectedValue.toNumber(globalObject);
        RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);

        constexpr double infinity = std::numeric_limits<double>::infinity();

        // special handing because (Infinity - Infinity) or (-Infinity - -Infinity) is NaN
        if ((received == infinity && expected == infinity) || (received == -infinity && expected == -infinity)) {
            return AsymmetricMatcherResult::PASS;
        } else {
            int32_t digits = digitsValue.toInt32(globalObject);
            RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);

            double threshold = 0.5 * std::pow(10.0, -digits);
            bool isClose = std::abs(expected - received) < threshold;
            return isClose ? AsymmetricMatcherResult::PASS : AsymmetricMatcherResult::FAIL;
        }
    } else if (auto* customMatcher = dynamicDowncast<JSExpectCustomAsymmetricMatcher>(matcherPropCell)) {
        if (!readFlagsAndProcessPromise(matcherProp, flags, globalObject, otherProp, constructorType))
            return AsymmetricMatcherResult::FAIL;

        // ignore the "not" flag here, because the custom matchers handle it themselves (accessing this.isNot)
        // and it would result in a double negation
        flags = flags & ~FLAG_NOT;

        bool passed = ExpectCustomAsymmetricMatcher__execute(customMatcher->wrapped(), JSValue::encode(matcherProp), globalObject, JSValue::encode(otherProp));
        RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
        return passed ? AsymmetricMatcherResult::PASS : AsymmetricMatcherResult::FAIL;
    } else if (matcherProp.isObject()) {
        auto& vm = JSC::getVM(globalObject);
        auto* matcherObj = matcherProp.getObject();
        JSValue asymmetricMatch = matcherObj->getIfPropertyExists(globalObject, Identifier::fromString(vm, "asymmetricMatch"_s));
        RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
        if (asymmetricMatch && asymmetricMatch.isCallable()) {
            JSC::CallData callData = JSC::getCallData(asymmetricMatch);
            JSC::MarkedArgumentBuffer args;
            args.append(otherProp);
            JSValue res = JSC::call(globalObject, asymmetricMatch, callData, matcherObj, args);
            RETURN_IF_EXCEPTION(throwScope, AsymmetricMatcherResult::FAIL);
            return res.toBoolean(globalObject) ? AsymmetricMatcherResult::PASS : AsymmetricMatcherResult::FAIL;
        }
    }

    return AsymmetricMatcherResult::NOT_MATCHER;
}

AsymmetricMatcherResult matchAsymmetricMatcher(JSGlobalObject* globalObject, JSValue matcherProp, JSValue otherProp, ThrowScope& throwScope)
{
    ExpectFlags flags = ExpectFlags();
    AsymmetricMatcherResult result = matchAsymmetricMatcherAndGetFlags(globalObject, matcherProp, otherProp, throwScope, flags);
    if (result != AsymmetricMatcherResult::NOT_MATCHER && (flags & FLAG_NOT)) {
        result = (result == AsymmetricMatcherResult::PASS) ? AsymmetricMatcherResult::FAIL : AsymmetricMatcherResult::PASS;
    }
    return result;
}

template<typename PromiseType, bool isInternal>
static void handlePromise(PromiseType* promise, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue ctx, Zig::FFIFunction resolverFunction, Zig::FFIFunction rejecterFunction)
{

    auto globalThis = static_cast<Zig::GlobalObject*>(globalObject);

    if constexpr (!isInternal) {
        JSFunction* performPromiseThenFunction = globalObject->performPromiseThenFunction();
        auto callData = JSC::getCallData(performPromiseThenFunction);
        ASSERT(callData.type != CallData::Type::None);

        MarkedArgumentBuffer arguments;
        arguments.append(promise);
        arguments.append(globalThis->thenable(resolverFunction));
        arguments.append(globalThis->thenable(rejecterFunction));
        arguments.append(jsUndefined());
        arguments.append(JSValue::decode(ctx));
        ASSERT(!arguments.hasOverflowed());
        // async context tracking is handled by performPromiseThenFunction internally.
        JSC::profiledCall(globalThis, JSC::ProfilingReason::Microtask, performPromiseThenFunction, callData, jsUndefined(), arguments);
    } else {
        promise->then(globalThis, resolverFunction, rejecterFunction);
    }
}

static bool canPerformFastPropertyEnumerationForIterationBun(Structure* s)
{
    if (s->hasNonReifiedStaticProperties()) {
        return false;
    }
    if (s->typeInfo().overridesGetOwnPropertySlot())
        return false;
    if (s->typeInfo().overridesAnyFormOfGetOwnPropertyNames())
        return false;
    // FIXME: Indexed properties can be handled.
    // https://bugs.webkit.org/show_bug.cgi?id=185358
    if (hasIndexedProperties(s->indexingType()))
        return false;
    if (s->hasAnyKindOfGetterSetterProperties())
        return false;
    if (s->isUncacheableDictionary() && s->typeInfo().type() != FinalObjectType)
        return false;
    // Cannot perform fast [[Put]] to |target| if the property names of the |source| contain "__proto__".
    if (s->hasUnderscoreProtoPropertyExcludingOriginalProto())
        return false;
    return true;
}

static bool mayBeAsymmetricMatcher(JSValue value)
{
    return value.isCell() && !value.isEmpty() && value.asCell()->type() == JSC::JSType(JSDOMWrapperType);
}

static ALWAYS_INLINE bool hasEqualityTesters(JSGlobalObject*)
{
    return false;
}

static NEVER_INLINE std::optional<bool> runEqualityTesters(JSGlobalObject*, ThrowScope&, JSValue, JSValue)
{
    return std::nullopt;
}

// Rules out most objects without a property lookup.
static ALWAYS_INLINE bool mayHaveAsymmetricMatchMethod(JSGlobalObject* globalObject, JSValue value)
{
    if (!value || !value.isCell())
        return false;
    JSCell* cell = value.asCell();
#if ENABLE(AOT)
    if (JSC::AOT::PropertyWalk::isCompiledObject(cell))
        return true;
#endif
    if (cell->type() != FinalObjectType && cell->type() != ObjectType)
        return false;
    Structure* structure = cell->structure();
    if (!structure->hasMonoProto() || structure->storedPrototype() != JSValue(globalObject->objectPrototype()))
        return true;
    auto* name = WebCore::builtinNames(globalObject->vm()).asymmetricMatchPublicName().impl();
    return !structure->seenProperties().ruleOut(CompactPtr<UniquedStringImpl>::encode(name));
}

// Values with the same structure both have the method or both don't, and two matchers are compared as plain objects.
static ALWAYS_INLINE bool oneMayHaveAsymmetricMatchMethod(JSGlobalObject* globalObject, JSValue a, JSValue b)
{
#if ENABLE(AOT)
    if (a && b && a.isCell() && b.isCell() && JSC::AOT::PropertyWalk::isCompiledObject(a.asCell()) && a.asCell()->structureID() == b.asCell()->structureID()) [[unlikely]]
        return Bun::onlyOneCompiledObjectHasOwn(globalObject->vm(), a.asCell(), b.asCell(), WebCore::builtinNames(globalObject->vm()).asymmetricMatchPublicName());
#endif
    if (a && b && a.isCell() && b.isCell() && a.asCell()->structureID() == b.asCell()->structureID())
        return false;
    return mayHaveAsymmetricMatchMethod(globalObject, a) || mayHaveAsymmetricMatchMethod(globalObject, b);
}

// Looks up asymmetricMatch() without running getters or Proxy traps. Returns an empty value if it isn't a method.
static JSValue asymmetricMatchMethod(JSGlobalObject* globalObject, JSValue value)
{
    if (!mayHaveAsymmetricMatchMethod(globalObject, value))
        return {};
    VM& vm = globalObject->vm();
    PropertyName name = WebCore::builtinNames(vm).asymmetricMatchPublicName();
    for (JSObject* object = asObject(value); object != globalObject->objectPrototype();) {
#if ENABLE(AOT)
        if (JSC::AOT::PropertyWalk::isCompiledObject(object)) {
            unsigned attributes = 0;
            if (JSValue method = JSC::AOT::PropertyWalk::getDirect(vm, object, name, &attributes)) {
                bool isAccessor = attributes & (PropertyAttribute::Accessor | PropertyAttribute::CustomAccessorOrValue);
                return !isAccessor && method.isCallable() ? method : JSValue();
            }
            JSValue prototype = object->getPrototypeDirect();
            if (!prototype.isObject())
                return {};
            object = asObject(prototype);
            continue;
        }
        if (vm.hasCompiledCode()) [[unlikely]]
            JSC::AOT::PropertyWalk::materializeLazyProperties(vm, object);
#endif
        if (object->type() != FinalObjectType && object->type() != ObjectType)
            return {};
        Structure* structure = object->structure();
        unsigned attributes;
        PropertyOffset offset = structure->get(vm, name, attributes);
        if (offset != invalidOffset) {
            if (attributes & (PropertyAttribute::Accessor | PropertyAttribute::CustomAccessorOrValue))
                return {};
            JSValue method = object->getDirect(offset);
            return method.isCallable() ? method : JSValue();
        }
        JSValue prototype = structure->storedPrototype(object);
        if (!prototype.isObject())
            return {};
        object = asObject(prototype);
    }
    return {};
}

// Jest and Vitest treat any object with an asymmetricMatch() method as a matcher. Returns nullopt if neither or both are.
static NEVER_INLINE std::optional<bool> matchUserAsymmetricMatcher(JSGlobalObject* globalObject, ThrowScope& scope, JSValue a, JSValue b)
{
    JSValue methodOfA = asymmetricMatchMethod(globalObject, a);
    JSValue methodOfB = asymmetricMatchMethod(globalObject, b);
    if (!methodOfA == !methodOfB) [[likely]]
        return std::nullopt;
    JSValue method = methodOfA ? methodOfA : methodOfB;
    JSValue other = methodOfA ? b : a;
    MarkedArgumentBuffer arguments;
    arguments.append(other ? other : jsUndefined());
    JSValue matched = JSC::call(globalObject, method, JSC::getCallData(method), methodOfA ? a : b, arguments);
    RETURN_IF_EXCEPTION(scope, false);
    return matched.toBoolean(globalObject);
}

// jsdom and happy-dom nodes are class instances, sometimes wrapped in a Proxy.
static ALWAYS_INLINE bool mayBeDOMNode(JSGlobalObject* globalObject, JSObject* object)
{
    JSC::JSType type = object->type();
#if ENABLE(AOT)
    if (type == CompiledObjectType)
        return object->getPrototypeDirect() != globalObject->objectPrototype();
#endif
    return type == ProxyObjectType || (type == FinalObjectType && object->getPrototypeDirect() != globalObject->objectPrototype());
}

// Jest's and vitest's `isDomNode`, but no getter or Proxy trap runs unless the value has an `isEqualNode`.
static bool isDOMNode(JSGlobalObject* globalObject, ThrowScope& scope, JSObject* object, JSValue& isEqualNode)
{
    VM& vm = globalObject->vm();
    if (!mayBeDOMNode(globalObject, object))
        return false;

    JSObject* target = object;
    while (auto* proxy = dynamicDowncast<ProxyObject>(target)) {
        if (proxy->isRevoked())
            return false;
        target = proxy->target();
    }
    {
        // Scoped, because a VMInquiry slot forbids entering the VM while it's alive.
        PropertySlot inquiry(target, PropertySlot::InternalMethodType::VMInquiry, &vm);
        bool hasIsEqualNode = target->getPropertySlot(globalObject, Identifier::fromString(vm, "isEqualNode"_s), inquiry);
        RETURN_IF_EXCEPTION(scope, false);
        if (!hasIsEqualNode)
            return false;
    }

    JSValue nodeType = object->get(globalObject, Identifier::fromString(vm, "nodeType"_s));
    RETURN_IF_EXCEPTION(scope, false);
    if (!nodeType.isNumber())
        return false;
    JSValue nodeName = object->get(globalObject, Identifier::fromString(vm, "nodeName"_s));
    RETURN_IF_EXCEPTION(scope, false);
    if (!nodeName.isString())
        return false;
    isEqualNode = object->get(globalObject, Identifier::fromString(vm, "isEqualNode"_s));
    RETURN_IF_EXCEPTION(scope, false);
    return isEqualNode.isCallable();
}

enum class DOMNodeComparison : uint8_t {
    Equal,
    StrictEqual,
    // For toMatchObject, where a plain-object pattern still matches a node by its properties.
    Match,
};

namespace Bun {
__attribute__((minsize)) NEVER_INLINE JSC::JSString* objectPrototypeToStringOutOfLine(JSC::JSGlobalObject* globalObject, JSC::JSValue value)
{
    return JSC::objectPrototypeToString(globalObject, value);
}
}

// The DOM node step of Jest's and vitest's `equals`. nullopt means fall through to comparing properties.
static NEVER_INLINE std::optional<bool> domNodesDequal(JSGlobalObject* globalObject, ThrowScope& scope, JSObject* o1, JSObject* o2, DOMNodeComparison comparison)
{
    VM& vm = globalObject->vm();
    JSValue isEqualNode;
    JSValue isEqualNodeOfOther;
    bool isNode1 = isDOMNode(globalObject, scope, o1, isEqualNode);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    if (!isNode1 && o1->structureID() == o2->structureID() && o1->type() == FinalObjectType && !o1->structure()->hasPolyProto())
        return std::nullopt;
    bool isNode2 = isDOMNode(globalObject, scope, o2, isEqualNodeOfOther);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    if (comparison == DOMNodeComparison::Match ? !(isNode1 && isNode2) : !(isNode1 || isNode2))
        return std::nullopt;

    JSString* tag1 = Bun::objectPrototypeToStringOutOfLine(globalObject, o1);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    JSString* tag2 = Bun::objectPrototypeToStringOutOfLine(globalObject, o2);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    bool sameTag = tag1->equal(globalObject, tag2);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    if (!sameTag)
        return false;
    if (!isNode1 || !isNode2)
        return std::nullopt;

    if (comparison == DOMNodeComparison::StrictEqual) {
        JSValue constructor1 = o1->get(globalObject, vm.propertyNames->constructor);
        RETURN_IF_EXCEPTION(scope, std::nullopt);
        JSValue constructor2 = o2->get(globalObject, vm.propertyNames->constructor);
        RETURN_IF_EXCEPTION(scope, std::nullopt);
        if (constructor1 != constructor2)
            return false;
    }

    MarkedArgumentBuffer arguments;
    arguments.append(o2);
    JSValue result = JSC::call(globalObject, isEqualNode, JSC::getCallData(isEqualNode), o1, arguments);
    RETURN_IF_EXCEPTION(scope, std::nullopt);
    return result.toBoolean(globalObject);
}

JSValue getIndexWithoutAccessors(JSGlobalObject* globalObject, JSObject* obj, uint64_t i)
{
    if (obj->canGetIndexQuickly(i)) {
        return obj->tryGetIndexQuickly(i);
    }

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    PropertySlot slot(obj, PropertySlot::InternalMethodType::Get);
    bool hasSlot = obj->methodTable()->getOwnPropertySlotByIndex(obj, globalObject, i, slot);
    RETURN_IF_EXCEPTION(scope, {});
    if (hasSlot) {
        if (!slot.isAccessor()) {
            RELEASE_AND_RETURN(scope, slot.getValue(globalObject, i));
        }
    }

    return JSValue();
}

template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity = false>
std::optional<bool> specialObjectsDequal(JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSCell* _Nonnull c1, JSCell* _Nonnull c2);

template<typename T>
static bool looseFloatContentsEqual(std::span<const T> a, std::span<const T> b)
{
    for (size_t i = 0; i < a.size(); i++) {
        if (a[i] != b[i])
            return false;
    }
    return true;
}

// Typed array elements and boxed string characters are synthesized by
// getOwnPropertySlot instead of being stored in the structure, so a structure with
// no named properties means nothing is left to compare once the contents match.
// Checking this keeps those comparisons off the index-enumerating slow path.
// Indexed storage counts too: an out-of-range index (`new String("ab")[5] = "x"`)
// is an own property node compares but the contents check would miss.
static ALWAYS_INLINE bool hasExtraOwnProperties(JSC::Structure* structure)
{
    return structure->outOfLineSize() != 0 || structure->inlineSize() != 0
        || hasIndexedProperties(structure->indexingType());
}

// node compares the non-index own properties of typed arrays as well;
// only the node entry point (checkPrototypes) pays for this.
template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity = false>
static bool nonIndexOwnPropertiesEqual(JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSC::JSObject* o1, JSC::JSObject* o2)
{
    VM& vm = globalObject->vm();
    JSC::PropertyNameArrayBuilder a1(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
    JSC::PropertyNameArrayBuilder a2(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
    o1->getOwnNonIndexPropertyNames(globalObject, a1, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(scope, false);
    o2->getOwnNonIndexPropertyNames(globalObject, a2, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(scope, false);

    if (a1.size() != a2.size()) {
        return false;
    }
    // Own-property-scoped reads: a plain get() would walk the prototype chain and let an inherited
    // key satisfy an own one. GetOwnProperty enforces name-for-name ownership in one lookup;
    // DontEnum is rejected since the name lists exclude non-enumerable properties.
    for (size_t i = 0; i < a1.size(); i++) {
        JSC::PropertyName propertyName(a1[i]);
        PropertySlot slot2(o2, PropertySlot::InternalMethodType::GetOwnProperty);
        bool o2Owns = o2->methodTable()->getOwnPropertySlot(o2, globalObject, propertyName, slot2);
        RETURN_IF_EXCEPTION(scope, false);
        if (!o2Owns || (slot2.attributes() & PropertyAttribute::DontEnum)) {
            return false;
        }
        JSValue v2 = slot2.getValue(globalObject, propertyName);
        RETURN_IF_EXCEPTION(scope, false);
        PropertySlot slot1(o1, PropertySlot::InternalMethodType::GetOwnProperty);
        bool o1Owns = o1->methodTable()->getOwnPropertySlot(o1, globalObject, propertyName, slot1);
        RETURN_IF_EXCEPTION(scope, false);
        if (!o1Owns || (slot1.attributes() & PropertyAttribute::DontEnum)) {
            // A getter above removed or redefined the property mid-iteration.
            return false;
        }
        JSValue v1 = slot1.getValue(globalObject, propertyName);
        RETURN_IF_EXCEPTION(scope, false);
        bool eq = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, v1, v2, gcBuffer, stack, scope, true);
        RETURN_IF_EXCEPTION(scope, false);
        if (!eq) {
            return false;
        }
    }
    return true;
}

// expect.arrayContaining() puts its matchers first. As in Jest, they get what the second object inherits, not what it hides.
static bool isMatcherOfUnlistedProperty(JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSValue value, JSObject* object, PropertyName name)
{
    bool mayBeBuiltIn = mayBeAsymmetricMatcher(value);
    if (!mayBeBuiltIn && !asymmetricMatchMethod(globalObject, value))
        return false;
    bool isHidden = object->hasOwnProperty(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (isHidden)
        return false;
    JSValue received = object->getIfPropertyExists(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (!received)
        return false;
    if (mayBeBuiltIn)
        return matchAsymmetricMatcher(globalObject, value, received, scope) == AsymmetricMatcherResult::PASS;
    return Bun__deepEquals<false, true, false>(globalObject, value, received, gcBuffer, stack, scope, true);
}

struct DeepEqualsMode {
    bool isStrict;
    bool enableAsymmetricMatchers;
    bool checkPrototypes;
    bool skipPrototypeIdentity;
    bool (*deepEquals)(JSC::JSGlobalObject*, JSValue, JSValue, MarkedArgumentBuffer&, Vector<std::pair<JSValue, JSValue>, 16>&, ThrowScope&, bool);
    bool (*nonIndexOwnPropertiesEqual)(JSC::JSGlobalObject*, MarkedArgumentBuffer&, Vector<std::pair<JSValue, JSValue>, 16>&, ThrowScope&, JSObject*, JSObject*);
    // A pointer, so that the modes without matchers don't refer to the test runner, which src/trim can remove.
    bool (*isMatcherOfUnlistedProperty)(JSC::JSGlobalObject*, MarkedArgumentBuffer&, Vector<std::pair<JSValue, JSValue>, 16>&, ThrowScope&, JSValue, JSObject*, PropertyName);
};

template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity>
static constexpr DeepEqualsMode deepEqualsMode {
    isStrict,
    enableAsymmetricMatchers,
    checkPrototypes,
    skipPrototypeIdentity,
    &Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>,
    checkPrototypes ? &nonIndexOwnPropertiesEqual<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity> : nullptr,
    enableAsymmetricMatchers ? &isMatcherOfUnlistedProperty : nullptr,
};

static ALWAYS_INLINE bool isStackOfError(VM& vm, JSObject* object, PropertyName name)
{
    return name == vm.propertyNames->stack && object->isErrorInstance();
}

static ALWAYS_INLINE bool pairedPropertyEqual(const DeepEqualsMode& mode, JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSObject* o1, JSObject* o2, PropertyName name)
{
    if (isStackOfError(globalObject->vm(), o1, name))
        return true;
    JSValue value1 = o1->get(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    JSValue value2 = o2->get(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (!value1 || !value2) [[unlikely]]
        return false;
    return mode.deepEquals(globalObject, value1, value2, gcBuffer, stack, scope, true);
}

enum class EnumeratedBy : uint8_t {
    First,
    Second,
};

static NEVER_INLINE bool unpairedPropertyEqual(const DeepEqualsMode& mode, JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSObject* o1, JSObject* o2, PropertyName name, EnumeratedBy enumeratedBy)
{
    VM& vm = globalObject->vm();
    if (mode.isStrict)
        return false;
    if (isStackOfError(vm, o1, name))
        return true;
    bool isInFirst = enumeratedBy == EnumeratedBy::First;
    JSValue value = (isInFirst ? o1 : o2)->get(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (!value) [[unlikely]]
        return false;
    if (value.isUndefined())
        return true;
    // How `message`, `cause` or `line` was set decides if an Error enumerates it. What it inherits as `__proto__` is its prototype.
    if (!o1->isErrorInstance() || name == vm.propertyNames->underscoreProto)
        return mode.enableAsymmetricMatchers && isInFirst && mode.isMatcherOfUnlistedProperty(globalObject, gcBuffer, stack, scope, value, o2, name);
    JSValue other = (isInFirst ? o2 : o1)->getIfPropertyExists(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (!other)
        return false;
    return mode.deepEquals(globalObject, isInFirst ? value : other, isInFirst ? other : value, gcBuffer, stack, scope, true);
}

class RemainingNames {
public:
    RemainingNames(const PropertyNameArrayBuilder& names, size_t start)
        : m_names(std::span(names.begin(), names.end()).subspan(start))
    {
        if (m_names.size() <= maxSizeToScan)
            return;
        m_set.reserveInitialCapacity(m_names.size());
        for (auto& name : m_names)
            m_set.add(name.impl());
    }

    bool contains(const Identifier& name) const
    {
        if (m_names.size() <= maxSizeToScan)
            return std::ranges::find(m_names, name) != m_names.end();
        return m_set.contains(name.impl());
    }

private:
    // Building the hash table only pays off from about 45 names on.
    static constexpr size_t maxSizeToScan = 32;
    std::span<const Identifier> m_names;
    HashSet<UniquedStringImpl*> m_set;
};

static NEVER_INLINE bool unpairedPropertiesOfSecondEqual(const DeepEqualsMode& mode, JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSObject* o1, const PropertyNameArrayBuilder& names1, JSObject* o2, const PropertyNameArrayBuilder& names2, size_t inSameOrder)
{
    RemainingNames rest1(names1, inSameOrder);
    for (size_t i = inSameOrder; i < names2.size(); i++) {
        if (rest1.contains(names2[i]))
            continue;
        bool isEqual = unpairedPropertyEqual(mode, globalObject, gcBuffer, stack, scope, o1, o2, names2[i], EnumeratedBy::Second);
        RETURN_IF_EXCEPTION(scope, false);
        if (!isEqual)
            return false;
    }
    return true;
}

// Inlined, because a frame of its own almost halves how deep the values can be nested.
static ALWAYS_INLINE bool enumeratedPropertiesEqual(const DeepEqualsMode& mode, JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSObject* o1, const PropertyNameArrayBuilder& names1, JSObject* o2, const PropertyNameArrayBuilder& names2)
{
    if (mode.isStrict && names1.size() != names2.size())
        return false;

    // The names are paired with each other: a lookup would also find what an object inherits or hides.
    size_t inSameOrder = 0;
    while (inSameOrder < names1.size() && inSameOrder < names2.size() && names1[inSameOrder] == names2[inSameOrder])
        inSameOrder++;

    RemainingNames rest2(names2, inSameOrder);
    size_t paired = 0;
    for (size_t i = 0; i < names1.size(); i++) {
        bool isPaired = i < inSameOrder || rest2.contains(names1[i]);
        paired += isPaired;
        bool isEqual = isPaired
            ? pairedPropertyEqual(mode, globalObject, gcBuffer, stack, scope, o1, o2, names1[i])
            : unpairedPropertyEqual(mode, globalObject, gcBuffer, stack, scope, o1, o2, names1[i], EnumeratedBy::First);
        RETURN_IF_EXCEPTION(scope, false);
        if (!isEqual)
            return false;
    }
    return paired == names2.size() || unpairedPropertiesOfSecondEqual(mode, globalObject, gcBuffer, stack, scope, o1, names1, o2, names2, inSameOrder);
}

// node's wellKnownConstructors set (lib/internal/util/comparisons.js), matched for any realm.
static bool isWellKnownConstructor(JSValue value)
{
    if (!value.isCell())
        return false;
    JSCell* cell = value.asCell();
    if (cell->type() != InternalFunctionType && cell->type() != JSFunctionType)
        return false;
    const ClassInfo* info = cell->classInfo();
    return info == JSC::ObjectConstructor::info()
        || info == JSC::ArrayConstructor::info()
        || info == JSC::FunctionConstructor::info()
        || info == JSC::RegExpConstructor::info()
        || info == JSC::JSPromiseConstructor::info()
        || info == JSC::StringConstructor::info()
        || info == JSC::SymbolConstructor::info()
        || info == JSC::BigIntConstructor::info()
        || info == JSC::BooleanConstructor::info()
        || info == JSC::NumberConstructor::info()
        || info == JSC::DateConstructor::info()
        || info == JSC::ErrorConstructor::info()
        || info == JSC::MapConstructor::info()
        || info == JSC::SetConstructor::info()
        || info == JSC::WeakMapConstructor::info()
        || info == JSC::WeakSetConstructor::info()
        || info == JSC::JSArrayBufferConstructor::info()
        || info == JSC::JSInt8ArrayConstructor::info()
        || info == JSC::JSInt16ArrayConstructor::info()
        || info == JSC::JSInt32ArrayConstructor::info()
        || info == JSC::JSUint8ArrayConstructor::info()
        || info == JSC::JSUint8ClampedArrayConstructor::info()
        || info == JSC::JSUint16ArrayConstructor::info()
        || info == JSC::JSUint32ArrayConstructor::info()
        || info == JSC::JSFloat16ArrayConstructor::info()
        || info == JSC::JSFloat32ArrayConstructor::info()
        || info == JSC::JSFloat64ArrayConstructor::info()
        || info == JSC::JSBigInt64ArrayConstructor::info()
        || info == JSC::JSBigUint64ArrayConstructor::info()
        || info == JSC::JSDataViewConstructor::info()
        || WebCore::isBufferConstructor(info);
}

#if ENABLE(AOT)
static NEVER_INLINE bool haveSameConstructorBesideTheirOwn(JSC::JSGlobalObject* globalObject, ThrowScope& scope, JSObject* first, JSObject* second)
{
    namespace PropertyWalk = JSC::AOT::PropertyWalk;
    VM& vm = globalObject->vm();
    const auto& name = vm.propertyNames->constructor;
    if (first->structureID() != second->structureID() || PropertyWalk::structureGuaranteesAbsence(first->structure(), name.impl()))
        return true;
    bool firstHasOwn = !!PropertyWalk::getDirect(vm, first, name, nullptr);
    if (!firstHasOwn && !PropertyWalk::getDirect(vm, second, name, nullptr))
        return true;
    PropertySlot slot(first, PropertySlot::InternalMethodType::Get);
    bool hasConstructor = first->getPropertySlot(globalObject, name, slot);
    RETURN_IF_EXCEPTION(scope, false);
    bool isTakenForShared = hasConstructor && slot.isCacheableValue() && slot.slotBase() != first && !first->structure()->hasPolyProto();
    if (!isTakenForShared)
        return true;
    JSValue constructorOfFirst = slot.getValue(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    if (constructorOfFirst.isUndefined() || (firstHasOwn && !isWellKnownConstructor(constructorOfFirst)))
        return true;
    JSValue constructorOfSecond = second->get(globalObject, name);
    RETURN_IF_EXCEPTION(scope, false);
    bool isSame = JSC::JSValue::strictEqual(globalObject, constructorOfFirst, constructorOfSecond);
    RETURN_IF_EXCEPTION(scope, false);
    return isSame;
}
#endif

static bool Bun__VM__isRunningVitestEntry(void*) { return false; }

template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity>
bool Bun__deepEquals(JSC::JSGlobalObject* globalObject, JSValue v1, JSValue v2, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, bool addToStack)
{
    VM& vm = globalObject->vm();
    if (!vm.isSafeToRecurse()) [[unlikely]] {
        throwStackOverflowError(globalObject, scope);
        return false;
    }

    // need to check this before primitives, asymmetric matchers
    // can match against any type of value.
    if constexpr (enableAsymmetricMatchers) {
        if (mayBeAsymmetricMatcher(v2)) {
            switch (matchAsymmetricMatcher(globalObject, v2, v1, scope)) {
            case AsymmetricMatcherResult::FAIL:
                return false;
            case AsymmetricMatcherResult::PASS:
                return true;
            case AsymmetricMatcherResult::NOT_MATCHER:
                // continue comparison
                RETURN_IF_EXCEPTION(scope, false);
                break;
            }
        } else if (mayBeAsymmetricMatcher(v1)) {
            switch (matchAsymmetricMatcher(globalObject, v1, v2, scope)) {
            case AsymmetricMatcherResult::FAIL:
                return false;
            case AsymmetricMatcherResult::PASS:
                return true;
            case AsymmetricMatcherResult::NOT_MATCHER:
                // continue comparison
                RETURN_IF_EXCEPTION(scope, false);
                break;
            }
        } else if (oneMayHaveAsymmetricMatchMethod(globalObject, v1, v2)) {
            if (auto matched = matchUserAsymmetricMatcher(globalObject, scope, v1, v2)) [[unlikely]]
                return *matched;
        }

        if (hasEqualityTesters(globalObject)) [[unlikely]] {
            if (auto verdict = runEqualityTesters(globalObject, scope, v1, v2))
                return *verdict;
        }
    }

    if (!v1.isEmpty() && !v2.isEmpty()) {
        auto same = JSC::sameValue(globalObject, v1, v2);
        RETURN_IF_EXCEPTION(scope, false);
        if (same) {
            return true;
        }
    }

    if (v1.isEmpty() || v2.isEmpty())
        return v1.isEmpty() == v2.isEmpty();

    if (v1.isPrimitive() || v2.isPrimitive())
        return false;

    RELEASE_ASSERT(v1.isCell());
    RELEASE_ASSERT(v2.isCell());

    const size_t length = stack.size();
    const auto originalGCBufferSize = gcBuffer.size();
    for (size_t i = 0; i < length; i++) {
        auto values = stack.at(i);
        bool firstMatches = JSC::JSValue::strictEqual(globalObject, values.first, v1);
        RETURN_IF_EXCEPTION(scope, false);
        bool secondMatches = JSC::JSValue::strictEqual(globalObject, values.second, v2);
        RETURN_IF_EXCEPTION(scope, false);
        if (firstMatches)
            return secondMatches;
        if (secondMatches)
            return false;
    }

    if (addToStack) {
        gcBuffer.append(v1);
        gcBuffer.append(v2);
        stack.append({ v1, v2 });
    }
    auto removeFromStack = WTF::makeScopeExit([&] {
        if (addToStack) {
            stack.removeAt(length);
            while (gcBuffer.size() > originalGCBufferSize)
                gcBuffer.removeLast();
        }
    });

    JSCell* c1 = v1.asCell();
    JSCell* c2 = v2.asCell();
    ASSERT(c1);
    ASSERT(c2);

    // node's objectComparisonStart (lib/internal/util/comparisons.js): the constructor /
    // [[Prototype]] rule in strict mode, then equal Object.prototype.toString tags in every mode.
    if constexpr (checkPrototypes) {
        JSObject* protoCheck1 = v1.getObject();
        JSObject* protoCheck2 = v2.getObject();
        if (protoCheck1 && protoCheck2) {
            if constexpr (!skipPrototypeIdentity) {
                const auto& constructorName = vm.propertyNames->constructor;
                PropertySlot slot1(protoCheck1, PropertySlot::InternalMethodType::Get);
                bool hasConstructor1 = protoCheck1->getPropertySlot(globalObject, constructorName, slot1);
                RETURN_IF_EXCEPTION(scope, false);
                JSValue constructor1 = hasConstructor1 ? slot1.getValue(globalObject, constructorName) : jsUndefined();
                RETURN_IF_EXCEPTION(scope, false);
                bool compareConstructors = isWellKnownConstructor(constructor1);
                if (!compareConstructors && !constructor1.isUndefined()) {
                    if (slot1.isTaintedByOpaqueObject()) {
                        PropertySlot ownSlot(protoCheck1, PropertySlot::InternalMethodType::GetOwnProperty);
                        bool hasOwnConstructor = protoCheck1->methodTable()->getOwnPropertySlot(protoCheck1, globalObject, constructorName, ownSlot);
                        RETURN_IF_EXCEPTION(scope, false);
                        compareConstructors = !hasOwnConstructor;
                    } else {
                        compareConstructors = slot1.slotBase() != protoCheck1;
#if ENABLE(AOT)
                        // An object of compiled code has what its layout lacks in a second object, which is then the slotBase().
                        if (compareConstructors && JSC::AOT::PropertyWalk::isCompiledObject(protoCheck1)) [[unlikely]]
                            compareConstructors = !JSC::AOT::PropertyWalk::getDirect(vm, protoCheck1, constructorName, nullptr);
#endif
                    }
                }
                if (compareConstructors) {
                    // Same mono-proto structure means the same prototype chain, so a data slot found on it is val2.constructor too.
                    bool inheritedFromSharedChain = slot1.isCacheableValue() && slot1.slotBase() != protoCheck1
                        && protoCheck1->structureID() == protoCheck2->structureID() && !protoCheck1->structure()->hasPolyProto();
                    if (!inheritedFromSharedChain) {
                        JSValue constructor2 = protoCheck2->get(globalObject, constructorName);
                        RETURN_IF_EXCEPTION(scope, false);
                        bool sameConstructor = JSC::JSValue::strictEqual(globalObject, constructor1, constructor2);
                        RETURN_IF_EXCEPTION(scope, false);
                        if (!sameConstructor) {
                            return false;
                        }
                    }
                } else {
                    JSValue proto1 = protoCheck1->getPrototype(globalObject);
                    RETURN_IF_EXCEPTION(scope, false);
                    JSValue proto2 = protoCheck2->getPrototype(globalObject);
                    RETURN_IF_EXCEPTION(scope, false);
                    if (proto1 != proto2) {
                        return false;
                    }
                }
            }
            JSString* tag1 = objectPrototypeToString(globalObject, protoCheck1);
            RETURN_IF_EXCEPTION(scope, false);
            JSString* tag2 = objectPrototypeToString(globalObject, protoCheck2);
            RETURN_IF_EXCEPTION(scope, false);
            if (tag1 != tag2) {
                bool sameTag = tag1->equal(globalObject, tag2);
                RETURN_IF_EXCEPTION(scope, false);
                if (!sameTag) {
                    return false;
                }
            }
        }
    }

    std::optional<bool> isSpecialEqual = specialObjectsDequal<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, gcBuffer, stack, scope, c1, c2);
    RETURN_IF_EXCEPTION(scope, false);
    if (isSpecialEqual.has_value()) return WTF::move(*isSpecialEqual);
    // The order makes no difference to two wrappers.
    if (c1->type() != c2->type() || (c1->type() != JSAsJSONType && c1->type() != JSDOMWrapperType)) {
        isSpecialEqual = specialObjectsDequal<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, gcBuffer, stack, scope, c2, c1);
        RETURN_IF_EXCEPTION(scope, false);
        if (isSpecialEqual.has_value()) return WTF::move(*isSpecialEqual);
    }
    JSObject* o1 = v1.getObject();
    JSObject* o2 = v2.getObject();

    bool v1Array = isArray(globalObject, v1);
    RETURN_IF_EXCEPTION(scope, false);
    bool v2Array = isArray(globalObject, v2);
    RETURN_IF_EXCEPTION(scope, false);

    if (v1Array != v2Array)
        return false;

    if (v1Array && v2Array && !(o1->isProxy() || o2->isProxy())) {
        JSC::JSArray* array1 = uncheckedDowncast<JSC::JSArray>(v1);
        JSC::JSArray* array2 = uncheckedDowncast<JSC::JSArray>(v2);

        size_t array1Length = array1->length();
        size_t array2Length = array2->length();
        if constexpr (isStrict) {
            if (array1Length != array2Length) {
                return false;
            }
        } else if constexpr (enableAsymmetricMatchers) {
            // Vitest's toEqual() compares the lengths. Jest's takes an item that isn't there for undefined.
            if (array1Length != array2Length && Bun__VM__isRunningVitestEntry(bunVM(globalObject))) {
                return false;
            }
        }

        uint64_t i = 0;
        for (; i < array1Length; i++) {
            JSValue left = getIndexWithoutAccessors(globalObject, o1, i);
            RETURN_IF_EXCEPTION(scope, false);
            JSValue right = getIndexWithoutAccessors(globalObject, o2, i);
            RETURN_IF_EXCEPTION(scope, false);

            if constexpr (isStrict) {
                if (left.isEmpty() && right.isEmpty()) {
                    continue;
                }
                if (left.isEmpty() || right.isEmpty()) {
                    return false;
                }
            }

            if constexpr (!isStrict) {
                if (((left.isEmpty() || right.isEmpty()) && (left.isUndefined() || right.isUndefined()))) {
                    continue;
                }
            }

            if constexpr (enableAsymmetricMatchers) {
                // A matcher gets what reading the element gives: the value of a getter, undefined for a hole or past the end.
                if (left.isEmpty() && mayBeAsymmetricMatcher(right)) {
                    left = o1->getIndex(globalObject, static_cast<unsigned>(i));
                    RETURN_IF_EXCEPTION(scope, false);
                } else if (right.isEmpty() && mayBeAsymmetricMatcher(left)) {
                    right = o2->getIndex(globalObject, static_cast<unsigned>(i));
                    RETURN_IF_EXCEPTION(scope, false);
                }
            }

            auto eql = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, left, right, gcBuffer, stack, scope, true);
            RETURN_IF_EXCEPTION(scope, false);
            if (!eql) return false;
        }

        for (; i < array2Length; i++) {
            JSValue right = getIndexWithoutAccessors(globalObject, o2, i);
            RETURN_IF_EXCEPTION(scope, false);

            if (((right.isEmpty() || right.isUndefined()))) {
                continue;
            }

            return false;
        }

        if constexpr (checkPrototypes) {
            // node compares own enumerable non-index string+symbol props via getOwnNonIndexProperties;
            // the Bun.deepEquals block below only compares symbols, so diverge here.
            return nonIndexOwnPropertiesEqual<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, gcBuffer, stack, scope, o1, o2);
        }

        JSC::PropertyNameArrayBuilder a1(vm, PropertyNameMode::Symbols, PrivateSymbolMode::Exclude);
        JSC::PropertyNameArrayBuilder a2(vm, PropertyNameMode::Symbols, PrivateSymbolMode::Exclude);
        JSObject::getOwnPropertyNames(o1, globalObject, a1, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);
        JSObject::getOwnPropertyNames(o2, globalObject, a2, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);

        if (!a1.size() && !a2.size()) [[likely]]
            return true;
        return enumeratedPropertiesEqual(deepEqualsMode<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>, globalObject, gcBuffer, stack, scope, o1, a1, o2, a2);
    }

    if constexpr (enableAsymmetricMatchers) {
        if (mayBeDOMNode(globalObject, o1) || mayBeDOMNode(globalObject, o2)) {
            auto nodesEqual = domNodesDequal(globalObject, scope, o1, o2, isStrict ? DOMNodeComparison::StrictEqual : DOMNodeComparison::Equal);
            RETURN_IF_EXCEPTION(scope, false);
            if (nodesEqual)
                return *nodesEqual;
        }
    }

    if constexpr (isStrict && !checkPrototypes && !skipPrototypeIdentity) {
#if ENABLE(AOT)
        if (vm.hasCompiledCode()) [[unlikely]] {
            JSC::AOT::PropertyWalk::materializeLazyProperties(vm, o1);
            JSC::AOT::PropertyWalk::materializeLazyProperties(vm, o2);
        }
#endif
        if (!equal(JSObject::calculatedClassName(o1), JSObject::calculatedClassName(o2))) {
            return false;
        }
    }

    JSC::Structure* o1Structure = o1->structure();
    if (Bun::listsOwnProperties(o1Structure)) {
        JSC::Structure* o2Structure = o2->structure();
        if (Bun::listsOwnProperties(o2Structure)) {

            bool result = true;
            bool sameStructure = o2Structure->id() == o1Structure->id();
            // Comparing values runs user getters that can rehash this PropertyTable mid-walk (use-after-free), so collect the pairs first and compare after.
            MarkedArgumentBuffer pairs;
            if (sameStructure) {
                o1Structure->forEachProperty(vm, [&](const PropertyTableEntry& entry) -> bool {
                    if (entry.attributes() & PropertyAttribute::DontEnum || PropertyName(entry.key()).isPrivateName()) {
                        return true;
                    }

                    JSValue left = o1->getDirect(entry.offset());
                    JSValue right = o2->getDirect(entry.offset());

                    if constexpr (!isStrict) {
                        if (left.isUndefined() && right.isEmpty()) {
                            return true;
                        }
                    }

                    if (!right) {
                        result = false;
                        return false;
                    }

                    pairs.appendWithCrashOnOverflow(left);
                    pairs.appendWithCrashOnOverflow(right);
                    return true;
                });
            } else {
                // How many of the properties that the walk over o2 counts are in `pairs`.
                size_t remain = 0;
                o1Structure->forEachProperty(vm, [&](const PropertyTableEntry& entry) -> bool {
                    if (entry.attributes() & PropertyAttribute::DontEnum || PropertyName(entry.key()).isPrivateName()) {
                        return true;
                    }

                    JSValue left = o1->getDirect(entry.offset());
                    JSValue right;
                    unsigned o2Attributes = 0;
                    PropertyOffset o2Offset = o2Structure->get(vm, JSC::PropertyName(entry.key()), o2Attributes);
                    if (o2Offset != invalidOffset && !(o2Attributes & PropertyAttribute::DontEnum)) {
                        right = o2->getDirect(o2Offset);
                    }

                    if constexpr (!isStrict) {
                        if (left.isUndefined() && right.isEmpty()) {
                            return true;
                        }
                    }

                    if (!right) {
                        result = false;
                        return false;
                    }

                    if (isStrict || !right.isUndefined()) {
                        remain++;
                    }
                    pairs.appendWithCrashOnOverflow(left);
                    pairs.appendWithCrashOnOverflow(right);
                    return true;
                });

                if (result) {
                    o2Structure->forEachProperty(vm, [&](const PropertyTableEntry& entry) -> bool {
                        if (entry.attributes() & PropertyAttribute::DontEnum || PropertyName(entry.key()).isPrivateName()) {
                            return true;
                        }

                        if constexpr (!isStrict) {
                            if (o2->getDirect(entry.offset()).isUndefined()) {
                                return true;
                            }
                        }

                        if (remain == 0) {
                            result = false;
                            return false;
                        }

                        remain--;
                        return true;
                    });
                }
            }

            if (!result) {
                return false;
            }

            // An equality tester can say a value doesn't equal itself, so identical pairs can't be skipped.
            bool sameIsEqual = true;
            if constexpr (enableAsymmetricMatchers)
                sameIsEqual = !hasEqualityTesters(globalObject);

            for (size_t i = 0; i < pairs.size(); i += 2) {
                JSValue left = pairs.at(i);
                JSValue right = pairs.at(i + 1);

                if (sameIsEqual) [[likely]] {
                    if (left == right) continue;
                    auto same = JSC::sameValue(globalObject, left, right);
                    RETURN_IF_EXCEPTION(scope, false);
                    if (same) continue;
                }

                auto eql = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, left, right, gcBuffer, stack, scope, true);
                RETURN_IF_EXCEPTION(scope, false);
                if (!eql) {
                    return false;
                }
            }

            return true;
        }
    }

#if ENABLE(AOT)
    if (JSC::AOT::PropertyWalk::isCompiledObject(o1) || JSC::AOT::PropertyWalk::isCompiledObject(o2)) {
        static_assert(!checkPrototypes || isStrict);
        bool sameIsEqual = true;
        if constexpr (enableAsymmetricMatchers)
            sameIsEqual = !hasEqualityTesters(globalObject);
        constexpr Bun::CompareCompiledObjects compareWhatIsNotListed = checkPrototypes && !skipPrototypeIdentity ? haveSameConstructorBesideTheirOwn : nullptr;
        auto areEqual = Bun::compareCompiledObjectProperties<isStrict, compareWhatIsNotListed>(globalObject, scope, o1, o2, sameIsEqual, [&](JSValue left, JSValue right) {
            return Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, left, right, gcBuffer, stack, scope, true);
        });
        RETURN_IF_EXCEPTION(scope, false);
        if (areEqual)
            return *areEqual;
    }
#endif

    JSC::PropertyNameArrayBuilder a1(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
    JSC::PropertyNameArrayBuilder a2(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
    if constexpr (checkPrototypes) {
        // node compares own enumerable properties only; getPropertyNames also
        // collects enumerable properties from the prototype chain.
        o1->methodTable()->getOwnPropertyNames(o1, globalObject, a1, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);
        o2->methodTable()->getOwnPropertyNames(o2, globalObject, a2, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);
    } else {
        o1->getPropertyNames(globalObject, a1, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);
        o2->getPropertyNames(globalObject, a2, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(scope, false);
    }

    return enumeratedPropertiesEqual(deepEqualsMode<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>, globalObject, gcBuffer, stack, scope, o1, a1, o2, a2);
}

static bool isTemporalObject(JSC::JSObject* object)
{
    return object->inherits<JSC::TemporalInstant>()
        || object->inherits<JSC::TemporalPlainDate>()
        || object->inherits<JSC::TemporalPlainDateTime>()
        || object->inherits<JSC::TemporalPlainTime>()
        || object->inherits<JSC::TemporalZonedDateTime>()
        || object->inherits<JSC::TemporalPlainYearMonth>()
        || object->inherits<JSC::TemporalPlainMonthDay>()
        || object->inherits<JSC::TemporalDuration>();
}

// Temporal objects keep their state in internal slots and have no own
// properties, so the generic own-property walk would call any two instances
// of a class equal. Compare the internal fields instead, the way JSDateType
// compares Dates. Returns std::nullopt only when neither side is a Temporal
// object.
static std::optional<bool> temporalObjectsDequal(JSC::JSObject* o1, JSC::JSObject* o2)
{
    if (auto* instant1 = dynamicDowncast<JSC::TemporalInstant>(o1)) {
        auto* instant2 = dynamicDowncast<JSC::TemporalInstant>(o2);
        return instant2 && instant1->exactTime() == instant2->exactTime();
    }
    if (auto* date1 = dynamicDowncast<JSC::TemporalPlainDate>(o1)) {
        auto* date2 = dynamicDowncast<JSC::TemporalPlainDate>(o2);
        return date2 && date1->plainDate() == date2->plainDate() && date1->calendarID() == date2->calendarID();
    }
    if (auto* dateTime1 = dynamicDowncast<JSC::TemporalPlainDateTime>(o1)) {
        auto* dateTime2 = dynamicDowncast<JSC::TemporalPlainDateTime>(o2);
        return dateTime2 && dateTime1->plainDate() == dateTime2->plainDate() && dateTime1->plainTime() == dateTime2->plainTime() && dateTime1->calendarID() == dateTime2->calendarID();
    }
    if (auto* time1 = dynamicDowncast<JSC::TemporalPlainTime>(o1)) {
        auto* time2 = dynamicDowncast<JSC::TemporalPlainTime>(o2);
        return time2 && time1->plainTime() == time2->plainTime();
    }
    if (auto* zoned1 = dynamicDowncast<JSC::TemporalZonedDateTime>(o1)) {
        auto* zoned2 = dynamicDowncast<JSC::TemporalZonedDateTime>(o2);
        return zoned2 && zoned1->exactTime() == zoned2->exactTime() && zoned1->timeZone() == zoned2->timeZone() && zoned1->calendarID() == zoned2->calendarID();
    }
    if (auto* yearMonth1 = dynamicDowncast<JSC::TemporalPlainYearMonth>(o1)) {
        auto* yearMonth2 = dynamicDowncast<JSC::TemporalPlainYearMonth>(o2);
        return yearMonth2 && yearMonth1->plainYearMonth() == yearMonth2->plainYearMonth() && yearMonth1->calendarID() == yearMonth2->calendarID();
    }
    if (auto* monthDay1 = dynamicDowncast<JSC::TemporalPlainMonthDay>(o1)) {
        auto* monthDay2 = dynamicDowncast<JSC::TemporalPlainMonthDay>(o2);
        return monthDay2 && monthDay1->plainMonthDay() == monthDay2->plainMonthDay() && monthDay1->calendarID() == monthDay2->calendarID();
    }
    if (auto* duration1 = dynamicDowncast<JSC::TemporalDuration>(o1)) {
        auto* duration2 = dynamicDowncast<JSC::TemporalDuration>(o2);
        if (!duration2)
            return false;
        // Field-wise: PT1H and PT60M are different Duration values.
        for (size_t i = 0; i < JSC::numberOfTemporalUnits; i++) {
            if (duration1->duration()[i] != duration2->duration()[i])
                return false;
        }
        return true;
    }
    // `o1` is not a Temporal object; a Temporal `o2` can then never be equal
    // (and must not reach the own-property walk).
    if (isTemporalObject(o2))
        return false;
    return std::nullopt;
}

// A KeyObject or CryptoKey keeps its key in an internal slot and has no own properties
// either. Own properties are still compared afterwards, like node does.
static bool keyObjectsDequal(JSC::JSObject* o1, JSC::JSObject* o2)
{
    auto* key1 = dynamicDowncast<Bun::JSKeyObject>(o1);
    auto* key2 = dynamicDowncast<Bun::JSKeyObject>(o2);
    if (key1 || key2)
        return key1 && key2 && key1->handle().equals(key2->handle()).value_or(false);

    auto* cryptoKey1 = dynamicDowncast<JSCryptoKey>(o1);
    auto* cryptoKey2 = dynamicDowncast<JSCryptoKey>(o2);
    if (cryptoKey1 || cryptoKey2)
        return cryptoKey1 && cryptoKey2 && Bun::KeyObject::cryptoKeysEqual(cryptoKey1->wrapped(), cryptoKey2->wrapped());

    return true;
}

// The per-type comparisons (Map, Set, Date, typed arrays, ...) are compiled once
// and take the mode at runtime; only the dispatch and the plain-object tail in
// `specialObjectsDequal` below stay specialised per mode.
static std::optional<bool> specialObjectsDequalSlow(const DeepEqualsMode& mode, JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSCell* _Nonnull c1, JSCell* _Nonnull c2)
{
    uint8_t c1Type = c1->type();
    uint8_t c2Type = c2->type();

    switch (c1Type) {
    case ArrayBufferType: {
        if (c2Type != ArrayBufferType) {
            return false;
        }

        JSC::ArrayBuffer* left = uncheckedDowncast<JSArrayBuffer>(c1)->impl();
        JSC::ArrayBuffer* right = uncheckedDowncast<JSArrayBuffer>(c2)->impl();
        size_t byteLength = left->byteLength();

        if (right->byteLength() != byteLength) {
            return false;
        }

        if (left->isShared() != right->isShared()) [[unlikely]] {
            return false;
        }

        if (left->isDetached() || right->isDetached()) [[unlikely]] {
            if (!mode.enableAsymmetricMatchers) {
                // Node wraps each side in `new Uint8Array(buf)` to compare bytes, which
                // throws on a detached ArrayBuffer; match that contract for node:assert/util.
                throwTypeError(globalObject, scope, "Cannot perform Construct on a detached ArrayBuffer"_s);
            }
            return false;
        }

        if (!WTF::equalSpans(left->span(), right->span()))
            return false;

        if (mode.checkPrototypes) {
            // node also compares own enumerable properties of ArrayBuffers.
            break;
        }
        return true;
    }
    case DataViewType: {
        if (!mode.checkPrototypes) {
            // Bun.deepEquals / bun:test compare DataViews as plain objects; reserve the byte
            // comparison for the node-parity instantiations.
            break;
        }
        if (c2Type != DataViewType) {
            return false;
        }

        // node compares DataViews by contents (their bytes at the view's
        // offset), then falls through to own enumerable properties.
        JSC::JSDataView* left = uncheckedDowncast<JSC::JSDataView>(c1);
        JSC::JSDataView* right = uncheckedDowncast<JSC::JSDataView>(c2);
        if (left->isDetached() || right->isDetached()) [[unlikely]] {
            // The C++ byteLength() accessor silently reports 0 for a detached
            // view; node reads the JS accessor, which throws. Keep node's
            // exact error contract.
            throwTypeError(globalObject, scope, "Cannot perform get DataView.prototype.byteLength on a detached or out-of-bounds ArrayBuffer"_s);
            return false;
        }
        size_t byteLength = left->byteLength();
        if (right->byteLength() != byteLength) {
            return false;
        }
        if (!WTF::equalSpans(std::span { static_cast<const uint8_t*>(left->vector()), byteLength },
                std::span { static_cast<const uint8_t*>(right->vector()), byteLength }))
            return false;
        // node compares DataView own properties via getOwnNonIndexProperties
        // (an extra integer-index key is ignored), so compare the non-index
        // keys directly instead of falling through to the full own-key walk.
        return mode.nonIndexOwnPropertiesEqual(globalObject, gcBuffer, stack, scope, left, right);
    }
    case JSDateType: {
        if (c2Type != JSDateType) {
            return false;
        }

        JSC::DateInstance* left = uncheckedDowncast<DateInstance>(c1);
        JSC::DateInstance* right = uncheckedDowncast<DateInstance>(c2);

        if (mode.checkPrototypes) {
            double time1 = left->internalNumber();
            double time2 = right->internalNumber();
            // node treats two invalid dates as equal, and compares own
            // enumerable properties as well.
            if (time1 != time2 && !(std::isnan(time1) && std::isnan(time2))) {
                return false;
            }
            break;
        }

        return left->internalNumber() == right->internalNumber();
    }
    case RegExpObjectType: {
        if (c2Type != RegExpObjectType) {
            return false;
        }

        if (JSC::RegExpObject* left = dynamicDowncast<JSC::RegExpObject>(c1)) {
            JSC::RegExpObject* right = dynamicDowncast<JSC::RegExpObject>(c2);

            if (!right) [[unlikely]] {
                return false;
            }

            if (left->regExp()->key() != right->regExp()->key()) {
                return false;
            }
            if (mode.checkPrototypes) {
                // node also compares `lastIndex` and own enumerable properties.
                bool sameLastIndex = JSC::sameValue(globalObject, left->getLastIndex(), right->getLastIndex());
                RETURN_IF_EXCEPTION(scope, {});
                if (!sameLastIndex) {
                    return false;
                }
                break;
            }
            return true;
        }

        return false;
    }
    case ErrorInstanceType: {
        if (c2Type != ErrorInstanceType) {
            return false;
        }

        // NOTE(@DonIsaac): could `left` ever _not_ be a JSC::ErrorInstance?
        if (JSC::ErrorInstance* left = dynamicDowncast<JSC::ErrorInstance>(c1)) {
            JSC::ErrorInstance* right = dynamicDowncast<JSC::ErrorInstance>(c2);

            if (!right) [[unlikely]] {
                return false;
            }

            if (left->errorType() != right->errorType()) {
                // quick check on ctors (does not handle subclasses)
                return false;
            }

            auto leftName = left->sanitizedNameString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            auto rightName = right->sanitizedNameString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            if (leftName != rightName) {
                // manual `.name` changes (usually in subclasses)
                return false;
            }

            auto leftMessage = left->sanitizedMessageString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            auto rightMessage = right->sanitizedMessageString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            if (leftMessage != rightMessage) {
                // `.message`
                return false;
            }

            // Vitest compares the causes only if the expected error has one, and the `errors` of an AggregateError.
            bool isLikeVitest = mode.enableAsymmetricMatchers && Bun__VM__isRunningVitestEntry(bunVM(globalObject));

            if (mode.isStrict && !isLikeVitest) {
                if (left->runtimeTypeForCause() != right->runtimeTypeForCause()) {
                    return false;
                }
            }

            VM& vm = JSC::getVM(globalObject);

            // `.cause` is non-enumerable, so it must be checked explicitly.
            // note that an undefined cause is different than a missing cause in
            // strict mode.
            const PropertyName cause(vm.propertyNames->cause);
            if (mode.isStrict && !isLikeVitest) {
                bool leftHasCause = left->hasProperty(globalObject, cause);
                RETURN_IF_EXCEPTION(scope, {});
                bool rightHasCause = right->hasProperty(globalObject, cause);
                RETURN_IF_EXCEPTION(scope, {});
                if (leftHasCause != rightHasCause) {
                    return false;
                }
            }
            auto leftCause = left->get(globalObject, cause);
            RETURN_IF_EXCEPTION(scope, {});
            auto rightCause = right->get(globalObject, cause);
            RETURN_IF_EXCEPTION(scope, {});
            bool causesEqual = (isLikeVitest && rightCause.isUndefined()) || mode.deepEquals(globalObject, leftCause, rightCause, gcBuffer, stack, scope, true);
            RETURN_IF_EXCEPTION(scope, {});
            if (!causesEqual) {
                return false;
            }

            if (isLikeVitest && left->errorType() == ErrorType::AggregateError) {
                auto leftErrors = left->get(globalObject, vm.propertyNames->errors);
                RETURN_IF_EXCEPTION(scope, {});
                auto rightErrors = right->get(globalObject, vm.propertyNames->errors);
                RETURN_IF_EXCEPTION(scope, {});
                bool errorsEqual = mode.deepEquals(globalObject, leftErrors, rightErrors, gcBuffer, stack, scope, true);
                RETURN_IF_EXCEPTION(scope, {});
                if (!errorsEqual) {
                    return false;
                }
            }

            // check arbitrary enumerable properties. `.stack` is not checked.
            left->materializeErrorInfoIfNeeded(vm);
            RETURN_IF_EXCEPTION(scope, {});
            right->materializeErrorInfoIfNeeded(vm);
            RETURN_IF_EXCEPTION(scope, {});
            JSC::PropertyNameArrayBuilder a1(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
            JSC::PropertyNameArrayBuilder a2(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
            left->getPropertyNames(globalObject, a1, DontEnumPropertiesMode::Exclude);
            RETURN_IF_EXCEPTION(scope, {});
            right->getPropertyNames(globalObject, a2, DontEnumPropertiesMode::Exclude);
            RETURN_IF_EXCEPTION(scope, {});

            return enumeratedPropertiesEqual(mode, globalObject, gcBuffer, stack, scope, left, a1, right, a2);
        }
        break;
    }
    case Int8ArrayType:
    case Uint8ArrayType:
    case Uint8ClampedArrayType:
    case Int16ArrayType:
    case Uint16ArrayType:
    case Int32ArrayType:
    case Uint32ArrayType:
    case Float16ArrayType:
    case Float32ArrayType:
    case Float64ArrayType:
    case BigInt64ArrayType:
    case BigUint64ArrayType: {
        if (!isTypedArrayType(static_cast<JSC::JSType>(c2Type)) || c1Type != c2Type) {
            return false;
        }

        auto info = c1->classInfo();
        auto info2 = c2->classInfo();
        if (!info || !info2) {
            return false;
        }

        // Strict mode also compares own non-index properties (e.g. symbols); loose
        // ignores them. The byte checks below still run first so a mismatch stays
        // O(bytes) and node's byte-level semantics (NaN payload bits) are preserved;
        // only the "bytes equal" exits defer to the property walk when extras exist.
        bool compareOwnProperties = false;
        if (mode.isStrict) {
            compareOwnProperties = hasExtraOwnProperties(c1->structure()) || hasExtraOwnProperties(c2->structure());
        }

        JSC::JSArrayBufferView* left = uncheckedDowncast<JSArrayBufferView>(c1);
        JSC::JSArrayBufferView* right = uncheckedDowncast<JSArrayBufferView>(c2);
        size_t byteLength = left->byteLength();

        if (right->byteLength() != byteLength) {
            return false;
        }

        if (byteLength == 0) {
            if (mode.checkPrototypes) {
                return mode.nonIndexOwnPropertiesEqual(globalObject, gcBuffer, stack, scope, left, right);
            }
            if (compareOwnProperties) break;
            return true;
        }

        if (right->isDetached() || left->isDetached()) [[unlikely]] {
            return false;
        }

        const void* vector = left->vector();
        const void* rightVector = right->vector();
        if (!vector || !rightVector) [[unlikely]] {
            return false;
        }

        // Equality testers see every element, so the byte comparison below can't be used.
        if (mode.enableAsymmetricMatchers && hasEqualityTesters(globalObject)) [[unlikely]] {
            size_t length = left->length();
            for (size_t i = 0; i < length; i++) {
                JSValue leftElement = left->getIndex(globalObject, i);
                RETURN_IF_EXCEPTION(scope, {});
                JSValue rightElement = right->getIndex(globalObject, i);
                RETURN_IF_EXCEPTION(scope, {});
                bool elementsEqual = mode.deepEquals(globalObject, leftElement, rightElement, gcBuffer, stack, scope, true);
                RETURN_IF_EXCEPTION(scope, {});
                if (!elementsEqual)
                    return false;
            }
            if (compareOwnProperties) break;
            return true;
        }

        if (vector == rightVector) [[unlikely]] {
            if (mode.checkPrototypes) {
                return mode.nonIndexOwnPropertiesEqual(globalObject, gcBuffer, stack, scope, left, right);
            }
            if (compareOwnProperties) break;
            return true;
        }

        // Float arrays in non-strict mode use IEEE == (+0/-0 equal, NaN != NaN); everything else
        // compares raw bytes. All results funnel to one tail so node-parity never skips own props.
        bool contentsEqual;
        if (!mode.isStrict && (c1Type == Float16ArrayType || c1Type == Float32ArrayType || c1Type == Float64ArrayType)) {
            if (c1Type == Float16ArrayType) {
                contentsEqual = looseFloatContentsEqual(std::span { static_cast<const WTF::Float16*>(vector), byteLength / sizeof(WTF::Float16) },
                    std::span { static_cast<const WTF::Float16*>(rightVector), byteLength / sizeof(WTF::Float16) });
            } else if (c1Type == Float32ArrayType) {
                contentsEqual = looseFloatContentsEqual(std::span { static_cast<const float*>(vector), byteLength / sizeof(float) },
                    std::span { static_cast<const float*>(rightVector), byteLength / sizeof(float) });
            } else { // Float64Array
                contentsEqual = looseFloatContentsEqual(std::span { static_cast<const double*>(vector), byteLength / sizeof(double) },
                    std::span { static_cast<const double*>(rightVector), byteLength / sizeof(double) });
            }
        } else {
            contentsEqual = WTF::equalSpans(std::span { static_cast<const uint8_t*>(vector), byteLength },
                std::span { static_cast<const uint8_t*>(rightVector), byteLength });
        }
        if (!contentsEqual) {
            return false;
        }
        if (mode.checkPrototypes) {
            return mode.nonIndexOwnPropertiesEqual(globalObject, gcBuffer, stack, scope, left, right);
        }
        if (compareOwnProperties) break;
        return true;
    }
    case StringObjectType: {
        if (c2Type != StringObjectType) {
            // A String subclass instance is DerivedStringObjectType. Only skipPrototype
            // mode, where the constructor is ignored, treats it as an equivalent boxed
            // string; every other mode keeps the existing "different type" answer.
            if (!(mode.isStrict && mode.skipPrototypeIdentity)) {
                return false;
            } else if (c2Type != DerivedStringObjectType) {
                return false;
            }
        }

        if (!mode.checkPrototypes && !mode.skipPrototypeIdentity) {
            if (!equal(JSObject::calculatedClassName(c1->getObject()), JSObject::calculatedClassName(c2->getObject()))) {
                return false;
            }
        }

        JSString* s1 = c1->toStringInline(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        JSString* s2 = c2->toStringInline(globalObject);
        RETURN_IF_EXCEPTION(scope, {});

        bool stringsEqual = s1->equal(globalObject, s2);
        RETURN_IF_EXCEPTION(scope, {});
        if (!stringsEqual) {
            return false;
        }
        if (mode.checkPrototypes || mode.isStrict) {
            // Only these modes compare extra own props on boxed primitives. Guarded so a plain
            // boxed string skips the per-char-index walk; `break` (not nonIndexOwnPropertiesEqual)
            // when extras exist so an out-of-range index still fails the compare, like node.
            if (hasExtraOwnProperties(c1->structure()) || hasExtraOwnProperties(c2->structure())) {
                break;
            }
        }
        return true;
    }
    case JSFunctionType:
    case InternalFunctionType:
    case CompiledClosureType:
    case SlimClosureType:
    case SlimClosureWithPropertiesType: {
        return false;
    }

    case JSAsJSONType:
    case JSDOMWrapperType: {
        if (c2Type == c1Type) {

            // https://github.com/oven-sh/bun/issues/4089
            // https://github.com/oven-sh/bun/issues/6492
            auto* url2 = dynamicDowncast<JSDOMURL>(c2);
            auto* url1 = dynamicDowncast<JSDOMURL>(c1);

            if (mode.isStrict) {
                // if one is a URL and the other is not a URL, toStrictEqual returns false.
                if ((url2 == nullptr) != (url1 == nullptr)) {
                    return false;
                }
            } else {
                if ((url1 == nullptr) != (url2 == nullptr)) {
                    goto compareAsNormalValue;
                }
            }

            if (url2 && url1) {
                // toEqual or toStrictEqual should return false when the URLs' href is not equal
                // But you could have added additional properties onto the
                // url object itself, so we must check those as well
                // But it's definitely not equal if the href() is not the same
                if (url1->wrapped().href() != url2->wrapped().href()) {
                    return false;
                }

                goto compareAsNormalValue;
            }

            // TODO: FormData.
            // It's complicated because it involves Blob.

            {
                auto urlSearchParams1 = dynamicDowncast<JSURLSearchParams>(c1);
                auto urlSearchParams2 = dynamicDowncast<JSURLSearchParams>(c2);
                if (urlSearchParams1 && urlSearchParams2) {
                    auto& wrapped1 = urlSearchParams1->wrapped();
                    auto& wrapped2 = urlSearchParams2->wrapped();
                    if (wrapped1.size() != wrapped2.size()) {
                        return false;
                    }

                    WTF::HashMap<WTF::String, std::pair<WTF::Vector<WTF::String, 1>, size_t>> pairsByKey;
                    auto iter1 = wrapped1.createIterator();
                    while (const auto& maybePair = iter1.next()) {
                        auto addResult = pairsByKey.add(maybePair->key, std::pair<WTF::Vector<WTF::String, 1>, size_t> {});
                        addResult.iterator->value.first.append(maybePair->value);
                    }

                    auto iter2 = wrapped2.createIterator();
                    while (const auto& maybePair = iter2.next()) {
                        auto it = pairsByKey.find(maybePair->key);
                        if (it == pairsByKey.end()) {
                            return false;
                        }
                        auto& [values, nextIndex] = it->value;
                        if (nextIndex >= values.size() || values[nextIndex] != maybePair->value) {
                            return false;
                        }
                        ++nextIndex;
                    }

                    goto compareAsNormalValue;
                } else {
                    if (mode.isStrict) {
                        // if one is a URLSearchParams and the other is not a URLSearchParams, toStrictEqual should return false.
                        if ((urlSearchParams2 == nullptr) != (urlSearchParams1 == nullptr)) {
                            return false;
                        }
                    } else {
                        if ((urlSearchParams1 == nullptr) != (urlSearchParams2 == nullptr)) {
                            goto compareAsNormalValue;
                        }
                    }
                }
            }

            {
                auto headers1 = dynamicDowncast<JSFetchHeaders>(c1);
                auto headers2 = dynamicDowncast<JSFetchHeaders>(c2);
                if (headers1 && headers2) {
                    auto& wrapped1 = headers1->wrapped();
                    const auto& wrapped2 = headers2->wrapped();
                    if (wrapped1.size() != wrapped2.size()) {
                        return false;
                    }

                    const auto& setCookies1 = wrapped1.getSetCookieHeaders();
                    const auto& setCookies2 = wrapped2.getSetCookieHeaders();
                    if (setCookies1.size() != setCookies2.size()) {
                        return false;
                    }
                    for (size_t i = 0; i < setCookies1.size(); i++) {
                        if (setCookies1[i] != setCookies2[i]) {
                            return false;
                        }
                    }

                    auto iter1 = wrapped1.createIterator();
                    while (const auto& maybePair = iter1.next()) {
                        const auto& key = maybePair->key;
                        if (equalIgnoringASCIICase(key, "set-cookie"_s))
                            continue;
                        const auto& value = maybePair->value;
                        const auto& maybeValue = wrapped2.get(key);
                        if (maybeValue.hasException()) {
                            return false;
                        }

                        if (maybeValue.returnValue() != value) {
                            return false;
                        }
                    }

                    goto compareAsNormalValue;
                } else {
                    if (mode.isStrict) {
                        // if one is a FetchHeaders and the other is not a FetchHeaders, toStrictEqual should return false.
                        if ((headers2 == nullptr) != (headers1 == nullptr)) {
                            return false;
                        }
                    } else {
                        if ((headers1 == nullptr) != (headers2 == nullptr)) {
                            goto compareAsNormalValue;
                        }
                    }
                }
            }
        }

        if (WebCore::JSCryptoKey::toWrapped(globalObject->vm(), c2))
            return false;

        goto compareAsNormalValue;

    compareAsNormalValue:
        break;
    }
    // globalThis is only equal to globalThis
    // NOTE: globalThis from JS is a JSGlobalProxy (GlobalProxyType) wrapping Zig::GlobalObject (GlobalObjectType)
    case GlobalObjectType: {
        if (c1Type != c2Type) return false;
        auto* g1 = dynamicDowncast<JSC::JSGlobalObject>(c1);
        auto* g2 = dynamicDowncast<JSC::JSGlobalObject>(c2);
        return g1->m_globalThis == g2->m_globalThis;
    }
    case GlobalProxyType: {
        auto* gp1 = dynamicDowncast<JSC::JSGlobalProxy>(c1);
        // The global of a node:vm context is compared by its properties, as in Node.
        if (gp1->target()->inherits<Bun::NodeVMGlobalObject>()) break;
        if (c1Type != c2Type) return false;
        auto* gp2 = dynamicDowncast<JSC::JSGlobalProxy>(c2);
        return gp1->target()->m_globalThis == gp2->target()->m_globalThis;
    }
    case NumberObjectType:
    case BooleanObjectType: {
        // Number and Boolean wrapper objects must be the same type and have the same internal value
        if (c1Type != c2Type) return false;
        JSValue val1 = uncheckedDowncast<JSWrapperObject>(c1)->internalValue();
        JSValue val2 = uncheckedDowncast<JSWrapperObject>(c2)->internalValue();
        bool same = JSC::sameValue(globalObject, val1, val2);
        RETURN_IF_EXCEPTION(scope, {});
        if (!same) return false;
        // Fall through to check own properties
        break;
    }
    default:
        break;
    }

    if (mode.checkPrototypes) {
        // node never considers distinct WeakMaps, WeakSets, or Promises equal
        // (their contents cannot be inspected).
        if (c1Type == JSC::JSWeakMapType || c1Type == JSC::JSWeakSetType || c1Type == JSC::JSPromiseType
            || c2Type == JSC::JSWeakMapType || c2Type == JSC::JSWeakSetType || c2Type == JSC::JSPromiseType) {
            return false;
        }
    }

    // Symbol and BigInt wrapper objects are plain ObjectType in JSC, so they are not
    // reachable from the switch above. Like Number and Boolean wrappers, they must be
    // the same kind of wrapper and hold the same internal value. Everything else --
    // object literals, arrays -- has its own JSType and skips this.
    if (c1Type == ObjectType) {
        JSObject* obj1 = c1->getObject();
        JSObject* obj2 = c2->getObject();
        if (obj1 && obj2) {
            std::optional<bool> temporalEqual = temporalObjectsDequal(obj1, obj2);
            if (temporalEqual.has_value())
                return temporalEqual;

            const bool isSymbol1 = obj1->inherits<SymbolObject>();
            const bool isBigInt1 = obj1->inherits<BigIntObject>();
            if (isSymbol1 || isBigInt1) {
                if (isSymbol1 != obj2->inherits<SymbolObject>() || isBigInt1 != obj2->inherits<BigIntObject>()) {
                    return false;
                }
                JSValue val1 = uncheckedDowncast<JSWrapperObject>(obj1)->internalValue();
                JSValue val2 = uncheckedDowncast<JSWrapperObject>(obj2)->internalValue();
                bool same = JSC::sameValue(globalObject, val1, val2);
                RETURN_IF_EXCEPTION(scope, {});
                if (!same) return false;
                // Fall through to check own properties
            }
        }
    }

    return std::nullopt;
}

template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity>
std::optional<bool> specialObjectsDequal(JSC::JSGlobalObject* globalObject, MarkedArgumentBuffer& gcBuffer, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>& stack, ThrowScope& scope, JSCell* _Nonnull c1, JSCell* _Nonnull c2)
{
    VM& vm = globalObject->vm();
    uint8_t c1Type = c1->type();
    uint8_t c2Type = c2->type();

    switch (c1Type) {
    // Map/Set stay specialised: expect(...).toEqual on collections is hot enough
    // that the per-entry recursion should be a direct call.
    case JSSetType: {
        if (c2Type != JSSetType) {
            return false;
        }

        JSSet* set1 = uncheckedDowncast<JSSet>(c1);
        JSSet* set2 = uncheckedDowncast<JSSet>(c2);

        if (set1->size() != set2->size()) {
            return false;
        }

        auto iter1 = JSSetIterator::create(vm, globalObject->setIteratorStructure(), set1, IterationKind::Keys);
        JSValue key1;
        while (iter1->next(globalObject, key1)) {
            bool has = set2->has(globalObject, key1);
            RETURN_IF_EXCEPTION(scope, {});
            if (has) {
                continue;
            }

            // We couldn't find the key in the second set. This may be a false positive due to how
            // JSValues are represented in JSC, so we need to fall back to a linear search to be sure.
            auto iter2 = JSSetIterator::create(vm, globalObject->setIteratorStructure(), set2, IterationKind::Keys);
            JSValue key2;
            bool foundMatchingKey = false;
            while (iter2->next(globalObject, key2)) {
                bool equal = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, key1, key2, gcBuffer, stack, scope, false);
                RETURN_IF_EXCEPTION(scope, {});
                if (equal) {
                    foundMatchingKey = true;
                    break;
                }
            }

            if (!foundMatchingKey) {
                return false;
            }
        }

        if constexpr (checkPrototypes) {
            // node also compares own enumerable properties of Sets.
            break;
        }
        return true;
    }
    case JSMapType: {
        if (c2Type != JSMapType) {
            return false;
        }

        JSMap* map1 = uncheckedDowncast<JSMap>(c1);
        JSMap* map2 = uncheckedDowncast<JSMap>(c2);
        size_t leftSize = map1->size();

        if (leftSize != map2->size()) {
            return false;
        }

        auto iter1 = JSMapIterator::create(vm, globalObject->mapIteratorStructure(), map1, IterationKind::Entries);
        JSValue key1, value1;
        while (iter1->nextKeyValue(globalObject, key1, value1)) {
            JSValue value2 = map2->get(globalObject, key1);
            RETURN_IF_EXCEPTION(scope, {});
            if (value2.isUndefined()) {
                // We couldn't find the key in the second map. This may be a false positive due to
                // how JSValues are represented in JSC, so we need to fall back to a linear search
                // to be sure.
                auto iter2 = JSMapIterator::create(vm, globalObject->mapIteratorStructure(), map2, IterationKind::Entries);
                JSValue key2;
                bool foundMatchingKey = false;
                while (iter2->nextKeyValue(globalObject, key2, value2)) {
                    bool keysEqual = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, key1, key2, gcBuffer, stack, scope, false);
                    RETURN_IF_EXCEPTION(scope, {});
                    if (keysEqual) {
                        foundMatchingKey = true;
                        break;
                    }
                }

                if (!foundMatchingKey) {
                    return false;
                }

                // Compare both values below.
            }

            bool valuesEqual = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(globalObject, value1, value2, gcBuffer, stack, scope, false);
            RETURN_IF_EXCEPTION(scope, {});
            if (!valuesEqual) {
                return false;
            }
        }

        if constexpr (checkPrototypes) {
            // node also compares own enumerable properties of Maps.
            break;
        }
        return true;
    }
    case ArrayBufferType:
    case DataViewType:
    case JSDateType:
    case RegExpObjectType:
    case ErrorInstanceType:
    case Int8ArrayType:
    case Uint8ArrayType:
    case Uint8ClampedArrayType:
    case Int16ArrayType:
    case Uint16ArrayType:
    case Int32ArrayType:
    case Uint32ArrayType:
    case Float16ArrayType:
    case Float32ArrayType:
    case Float64ArrayType:
    case BigInt64ArrayType:
    case BigUint64ArrayType:
    case StringObjectType:
    case JSFunctionType:
    case InternalFunctionType:
    case CompiledClosureType:
    case SlimClosureType:
    case SlimClosureWithPropertiesType:
    case JSAsJSONType:
    case JSDOMWrapperType:
    case GlobalObjectType:
    case GlobalProxyType:
    case NumberObjectType:
    case BooleanObjectType:
        return specialObjectsDequalSlow(deepEqualsMode<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>, globalObject, gcBuffer, stack, scope, c1, c2);
    default:
        break;
    }

    if constexpr (checkPrototypes) {
        // node never considers distinct WeakMaps, WeakSets, or Promises equal
        // (their contents cannot be inspected).
        if (c1Type == JSC::JSWeakMapType || c1Type == JSC::JSWeakSetType || c1Type == JSC::JSPromiseType
            || c2Type == JSC::JSWeakMapType || c2Type == JSC::JSWeakSetType || c2Type == JSC::JSPromiseType) {
            return false;
        }
    }

    // Symbol and BigInt wrapper objects are plain ObjectType in JSC, so they are not
    // reachable from the switch above. Like Number and Boolean wrappers, they must be
    // the same kind of wrapper and hold the same internal value. Everything else --
    // object literals, arrays -- has its own JSType and skips this.
    if (c1Type == ObjectType) {
        JSObject* obj1 = c1->getObject();
        JSObject* obj2 = c2->getObject();
        if (obj1 && obj2) {
            std::optional<bool> temporalEqual = temporalObjectsDequal(obj1, obj2);
            if (temporalEqual.has_value())
                return temporalEqual;

            if (!keyObjectsDequal(obj1, obj2))
                return false;

            const bool isSymbol1 = obj1->inherits<SymbolObject>();
            const bool isBigInt1 = obj1->inherits<BigIntObject>();
            if (isSymbol1 || isBigInt1) {
                if (isSymbol1 != obj2->inherits<SymbolObject>() || isBigInt1 != obj2->inherits<BigIntObject>()) {
                    return false;
                }
                JSValue val1 = uncheckedDowncast<JSWrapperObject>(obj1)->internalValue();
                JSValue val2 = uncheckedDowncast<JSWrapperObject>(obj2)->internalValue();
                bool same = JSC::sameValue(globalObject, val1, val2);
                RETURN_IF_EXCEPTION(scope, {});
                if (!same) return false;
                // Fall through to check own properties
            }
        }
    }

    return std::nullopt;
}

// Only `Bun.deepEquals` in BunObject.cpp uses these two. The others are instantiated by their uses in this file.
template bool Bun__deepEquals<true, false, false, true>(JSC::JSGlobalObject*, JSValue, JSValue, MarkedArgumentBuffer&, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>&, ThrowScope&, bool);
template bool Bun__deepEquals<false, false, false, false>(JSC::JSGlobalObject*, JSValue, JSValue, MarkedArgumentBuffer&, Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16>&, ThrowScope&, bool);

/**
 * @brief `Bun.deepMatch(a, b)`
 *
 * @note
 * The sets recording already visited properties (`seenObjProperties`,
 * `seenSubsetProperties`, and `gcBuffer`) aren not needed when both
 * `enableAsymmetricMatchers` and `isMatchingObjectContaining` are true. In
 * this case, it is safe to pass a `nullptr`.
 *
 * `gcBuffer` ensures JSC's stack scan does not come up empty-handed and free
 * properties currently within those stacks. Likely unnecessary, but better to
 * be safe tnan sorry
 *
 * @tparam enableAsymmetricMatchers
 * @param objValue
 * @param seenObjProperties already visited properties of `objValue`.
 * @param subsetValue
 * @param seenSubsetProperties already visited properties of `subsetValue`.
 * @param globalObject
 * @param throwScope
 * @param gcBuffer
 * @param replacePropsWithAsymmetricMatchers
 * @param isMatchingObjectContaining
 *
 * @return true
 * @return false
 */
template<bool enableAsymmetricMatchers>
bool Bun__deepMatch(
    JSValue objValue,
    std::set<EncodedJSValue>* seenObjProperties,
    JSValue subsetValue,
    std::set<EncodedJSValue>* seenSubsetProperties,
    JSGlobalObject* globalObject,
    ThrowScope& throwScope,
    MarkedArgumentBuffer* gcBuffer,
    bool replacePropsWithAsymmetricMatchers,
    bool isMatchingObjectContaining)
{

    // Caller must ensure only objects are passed to this function.
    ASSERT(objValue.isCell());
    ASSERT(subsetValue.isCell());
    // fast path for reference equality.
    if (objValue == subsetValue) return true;
    VM& vm = globalObject->vm();
    if (!vm.isSafeToRecurse()) [[unlikely]] {
        throwStackOverflowError(globalObject, throwScope);
        return false;
    }
    JSObject* obj = objValue.getObject();
    JSObject* subsetObj = subsetValue.getObject();

    if constexpr (enableAsymmetricMatchers) {
        if (mayBeDOMNode(globalObject, obj) && mayBeDOMNode(globalObject, subsetObj)) {
            auto nodesEqual = domNodesDequal(globalObject, throwScope, obj, subsetObj, DOMNodeComparison::Match);
            RETURN_IF_EXCEPTION(throwScope, false);
            if (nodesEqual)
                return *nodesEqual;
        }
    }

    PropertyNameArrayBuilder subsetProps(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Include);
    subsetObj->methodTable()->getOwnPropertyNames(subsetObj, globalObject, subsetProps, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(throwScope, false);

    // TODO: add fast paths for:
    // - two "simple" objects (using ->forEachProperty in both)
    // - two "simple" arrays
    // similar to what is done in deepEquals (canPerformFastPropertyEnumerationForIterationBun)

    // arrays should match exactly
    bool objIsArray = isArray(globalObject, objValue);
    RETURN_IF_EXCEPTION(throwScope, false);
    bool subsetIsArray = isArray(globalObject, subsetValue);
    RETURN_IF_EXCEPTION(throwScope, false);
    if (objIsArray != subsetIsArray) {
        if constexpr (enableAsymmetricMatchers) {
            if (isMatchingObjectContaining || subsetIsArray) {
                return false;
            }
        } else {
            return false;
        }
    }
    if (objIsArray && subsetIsArray) {
        if (obj->getArrayLength() != subsetObj->getArrayLength()) {
            return false;
        }
        PropertyNameArrayBuilder objProps(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Include);
        obj->methodTable()->getOwnPropertyNames(obj, globalObject, objProps, DontEnumPropertiesMode::Exclude);
        RETURN_IF_EXCEPTION(throwScope, false);
        if (objProps.size() != subsetProps.size()) {
            return false;
        }
    }

    for (const auto& property : subsetProps) {
        JSValue prop;
        if (property == vm.propertyNames->underscoreProto) {
            JSObject* cur = obj;
            size_t protoDepth = 0;
            while (cur) {
                if (!vm.isSafeToRecurse() || ++protoDepth > 1024) [[unlikely]] {
                    throwStackOverflowError(globalObject, throwScope);
                    return false;
                }
                PropertySlot slot(obj, PropertySlot::InternalMethodType::GetOwnProperty);
                bool found = cur->methodTable()->getOwnPropertySlot(cur, globalObject, property, slot);
                RETURN_IF_EXCEPTION(throwScope, false);
                if (found) {
                    if (cur == globalObject->objectPrototype() && !isMatchingObjectContaining) break;
                    prop = slot.getValue(globalObject, property);
                    RETURN_IF_EXCEPTION(throwScope, false);
                    break;
                }
                JSValue proto = cur->getPrototype(globalObject);
                RETURN_IF_EXCEPTION(throwScope, false);
                cur = proto.isObject() ? asObject(proto) : nullptr;
            }
        } else {
            prop = obj->getIfPropertyExists(globalObject, property);
            RETURN_IF_EXCEPTION(throwScope, false);
        }
        if (prop.isEmpty()) {
            return false;
        }

        JSValue subsetProp = subsetObj->get(globalObject, property);
        RETURN_IF_EXCEPTION(throwScope, false);

        JSCell* subsetPropCell = !subsetProp.isEmpty() && subsetProp.isCell() ? subsetProp.asCell() : nullptr;
        JSCell* propCell = prop.isCell() ? prop.asCell() : nullptr;

        if constexpr (enableAsymmetricMatchers) {
            if (subsetPropCell && subsetPropCell->isObject()) {
                switch (matchAsymmetricMatcher(globalObject, subsetProp, prop, throwScope)) {
                case AsymmetricMatcherResult::FAIL:
                    return false;
                case AsymmetricMatcherResult::PASS:
                    if (replacePropsWithAsymmetricMatchers) {
                        obj->putDirectMayBeIndex(globalObject, property, subsetProp);
                        RETURN_IF_EXCEPTION(throwScope, false);
                    }
                    // continue to next subset prop
                    continue;
                case AsymmetricMatcherResult::NOT_MATCHER:
                    break;
                }
                RETURN_IF_EXCEPTION(throwScope, false);
            }
            if (propCell && propCell->isObject()) {
                switch (matchAsymmetricMatcher(globalObject, prop, subsetProp, throwScope)) {
                case AsymmetricMatcherResult::FAIL:
                    return false;
                case AsymmetricMatcherResult::PASS:
                    if (replacePropsWithAsymmetricMatchers) {
                        subsetObj->putDirectMayBeIndex(globalObject, property, prop);
                        RETURN_IF_EXCEPTION(throwScope, false);
                    }
                    // continue to next subset prop
                    continue;
                case AsymmetricMatcherResult::NOT_MATCHER:
                    break;
                }
                RETURN_IF_EXCEPTION(throwScope, false);
            }
        }

        if (subsetProp.isObject() and prop.isObject()) {
            // if this is called from inside an objectContaining asymmetric matcher, it should behave slightly differently:
            // in such case, it expects exhaustive matching of any nested object properties, not just a subset,
            // and the user would need to opt-in to subset matching by using another nested objectContaining matcher
            if (enableAsymmetricMatchers && isMatchingObjectContaining) {
                Vector<std::pair<JSValue, JSValue>, 16> stack;
                MarkedArgumentBuffer gcBuffer;
                auto eql = Bun__deepEquals<false, true, false>(globalObject, prop, subsetProp, gcBuffer, stack, throwScope, true);
                RETURN_IF_EXCEPTION(throwScope, false);
                if (!eql) return false;
            } else {
                ASSERT(seenObjProperties != nullptr);
                ASSERT(seenSubsetProperties != nullptr);
                ASSERT(gcBuffer != nullptr);
                auto didInsertProp = seenObjProperties->insert(JSC::JSValue::encode(prop));
                auto didInsertSubset = seenSubsetProperties->insert(JSC::JSValue::encode(subsetProp));
                gcBuffer->append(prop);
                gcBuffer->append(subsetProp);
                // property cycle detected (both already active on current stack)
                if (!didInsertProp.second && !didInsertSubset.second) continue;
                bool matched = Bun__deepMatch<enableAsymmetricMatchers>(prop, seenObjProperties, subsetProp, seenSubsetProperties, globalObject, throwScope, gcBuffer, replacePropsWithAsymmetricMatchers, isMatchingObjectContaining);
                if (didInsertProp.second) seenObjProperties->erase(JSC::JSValue::encode(prop));
                if (didInsertSubset.second) seenSubsetProperties->erase(JSC::JSValue::encode(subsetProp));
                if (!matched) {
                    return false;
                }
            }
        } else {
            auto same = JSC::sameValue(globalObject, prop, subsetProp);
            RETURN_IF_EXCEPTION(throwScope, false);
            if (!same) return false;
        }
    }

    return true;
}

struct DeepMatchCopyEntry {
    JSObject* obj;
    JSObject* subset;
    JSObject* copy;
};

static JSObject* Bun__deepMatchCopyImpl(
    JSValue objValue,
    JSValue subsetValue,
    JSGlobalObject* globalObject,
    ThrowScope& throwScope,
    Vector<DeepMatchCopyEntry, 16>& active,
    MarkedArgumentBuffer& gcBuffer,
    bool stopOnMismatch,
    bool& allMatched)
{
    ASSERT(objValue.isObject() && subsetValue.isObject());
    VM& vm = globalObject->vm();
    if (!vm.isSafeToRecurse()) [[unlikely]] {
        throwStackOverflowError(globalObject, throwScope);
        allMatched = false;
        return nullptr;
    }

    JSObject* obj = objValue.getObject();
    JSObject* subsetObj = subsetValue.getObject();

    for (const auto& entry : active) {
        if (entry.obj == obj && entry.subset == subsetObj)
            return entry.copy;
    }

    bool objIsArray = isArray(globalObject, objValue);
    RETURN_IF_EXCEPTION(throwScope, nullptr);
    bool subsetIsArray = isArray(globalObject, subsetValue);
    RETURN_IF_EXCEPTION(throwScope, nullptr);

    JSObject* copy = nullptr;
    if (objIsArray) {
        copy = JSC::constructEmptyArray(globalObject, nullptr, obj->getArrayLength());
    } else {
        JSValue proto = obj->getPrototype(globalObject);
        RETURN_IF_EXCEPTION(throwScope, nullptr);
        if (proto.isNull())
            copy = JSC::constructEmptyObject(vm, globalObject->nullPrototypeObjectStructure());
        else
            copy = JSC::constructEmptyObject(globalObject, proto.isObject() ? asObject(proto) : globalObject->objectPrototype());
    }
    RETURN_IF_EXCEPTION(throwScope, nullptr);
    gcBuffer.append(copy);

    if (objIsArray != subsetIsArray)
        allMatched = false;
    else if (objIsArray && subsetIsArray && obj->getArrayLength() != subsetObj->getArrayLength())
        allMatched = false;

    active.append({ obj, subsetObj, copy });
    auto popActive = makeScopeExit([&] { active.removeLast(); });

    PropertyNameArrayBuilder objProps(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Include);
    obj->methodTable()->getOwnPropertyNames(obj, globalObject, objProps, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(throwScope, nullptr);

    PropertyNameArrayBuilder subsetProps(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Include);
    subsetObj->methodTable()->getOwnPropertyNames(subsetObj, globalObject, subsetProps, DontEnumPropertiesMode::Exclude);
    RETURN_IF_EXCEPTION(throwScope, nullptr);

    if (objIsArray && subsetIsArray && objProps.size() != subsetProps.size())
        allMatched = false;

    for (const auto& property : objProps) {
        JSValue val = obj->getIfPropertyExists(globalObject, property);
        RETURN_IF_EXCEPTION(throwScope, nullptr);
        if (val.isEmpty()) continue;
        copy->putDirectMayBeIndex(globalObject, property, val);
        RETURN_IF_EXCEPTION(throwScope, nullptr);
    }

    for (const auto& property : subsetProps) {
        JSValue prop;
        if (property == vm.propertyNames->underscoreProto) {
            JSObject* cur = obj;
            size_t protoDepth = 0;
            while (cur) {
                if (!vm.isSafeToRecurse() || ++protoDepth > 1024) [[unlikely]] {
                    throwStackOverflowError(globalObject, throwScope);
                    allMatched = false;
                    return nullptr;
                }
                PropertySlot slot(obj, PropertySlot::InternalMethodType::GetOwnProperty);
                bool found = cur->methodTable()->getOwnPropertySlot(cur, globalObject, property, slot);
                RETURN_IF_EXCEPTION(throwScope, nullptr);
                if (found) {
                    if (cur == globalObject->objectPrototype()) break;
                    prop = slot.getValue(globalObject, property);
                    RETURN_IF_EXCEPTION(throwScope, nullptr);
                    break;
                }
                JSValue proto = cur->getPrototype(globalObject);
                RETURN_IF_EXCEPTION(throwScope, nullptr);
                cur = proto.isObject() ? asObject(proto) : nullptr;
            }
        } else {
            prop = obj->getIfPropertyExists(globalObject, property);
            RETURN_IF_EXCEPTION(throwScope, nullptr);
        }
        if (prop.isEmpty()) {
            allMatched = false;
            if (stopOnMismatch) return nullptr;
            continue;
        }

        JSValue subsetProp = subsetObj->get(globalObject, property);
        RETURN_IF_EXCEPTION(throwScope, nullptr);

        if (subsetProp.isObject()) {
            switch (matchAsymmetricMatcher(globalObject, subsetProp, prop, throwScope)) {
            case AsymmetricMatcherResult::FAIL:
                allMatched = false;
                if (stopOnMismatch) return nullptr;
                continue;
            case AsymmetricMatcherResult::PASS:
                copy->putDirectMayBeIndex(globalObject, property, subsetProp);
                RETURN_IF_EXCEPTION(throwScope, nullptr);
                continue;
            case AsymmetricMatcherResult::NOT_MATCHER:
                break;
            }
            RETURN_IF_EXCEPTION(throwScope, nullptr);
        }

        if (prop.isObject()) {
            switch (matchAsymmetricMatcher(globalObject, prop, subsetProp, throwScope)) {
            case AsymmetricMatcherResult::FAIL:
                allMatched = false;
                if (stopOnMismatch) return nullptr;
                continue;
            case AsymmetricMatcherResult::PASS:
                continue;
            case AsymmetricMatcherResult::NOT_MATCHER:
                break;
            }
            RETURN_IF_EXCEPTION(throwScope, nullptr);
        }

        if (subsetProp.isObject() && prop.isObject()) {
            JSObject* childCopy = Bun__deepMatchCopyImpl(prop, subsetProp, globalObject, throwScope, active, gcBuffer, stopOnMismatch, allMatched);
            RETURN_IF_EXCEPTION(throwScope, nullptr);
            if (childCopy) {
                copy->putDirectMayBeIndex(globalObject, property, childCopy);
                RETURN_IF_EXCEPTION(throwScope, nullptr);
            } else if (stopOnMismatch) {
                return nullptr;
            }
        } else {
            bool same = JSC::sameValue(globalObject, prop, subsetProp);
            RETURN_IF_EXCEPTION(throwScope, nullptr);
            if (!same) {
                allMatched = false;
                if (stopOnMismatch) return nullptr;
            }
        }
    }

    return copy;
}


// anonymous namespace to avoid name collision
namespace {
template<bool isStrict, bool enableAsymmetricMatchers, bool checkPrototypes, bool skipPrototypeIdentity = false>
inline bool deepEqualsWrapperImpl(JSC::EncodedJSValue a, JSC::EncodedJSValue b, JSC::JSGlobalObject* global)
{
    auto& vm = global->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    Vector<std::pair<JSC::JSValue, JSC::JSValue>, 16> stack;
    MarkedArgumentBuffer args;
    bool result = Bun__deepEquals<isStrict, enableAsymmetricMatchers, checkPrototypes, skipPrototypeIdentity>(global, JSC::JSValue::decode(a), JSC::JSValue::decode(b), args, stack, scope, true);
    RELEASE_AND_RETURN(scope, result);
}
}

extern "C" {

bool WebCore__FetchHeaders__isEmpty(WebCore::FetchHeaders* arg0)
{
    return arg0->size() == 0;
}

WebCore::FetchHeaders* WebCore__FetchHeaders__createEmpty()
{
    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });
    return headers;
}
void WebCore__FetchHeaders__append(WebCore::FetchHeaders* headers, const ZigString* arg1, const ZigString* arg2,
    JSC::JSGlobalObject* lexicalGlobalObject)
{
    auto throwScope = DECLARE_THROW_SCOPE(lexicalGlobalObject->vm());
    WebCore::propagateException(*lexicalGlobalObject, throwScope, headers->append(Zig::toString(*arg1), Zig::toString(*arg2)));
    RELEASE_AND_RETURN(throwScope, );
}
extern "C" void Bun__FetchHeaders__throwInvalidInit(JSC::JSGlobalObject*, const char*, JSC::EncodedJSValue);

WebCore::FetchHeaders* WebCore__FetchHeaders__cast_(JSC::EncodedJSValue JSValue0, JSC::VM* vm)
{
    return WebCoreCast<WebCore::JSFetchHeaders, WebCore::FetchHeaders>(JSValue0);
}

WebCore::FetchHeaders* WebCore__FetchHeaders__createFromJS(JSC::JSGlobalObject* lexicalGlobalObject, JSC::EncodedJSValue argument0_)
{
    EnsureStillAliveScope argument0 = JSC::JSValue::decode(argument0_);

    auto throwScope = DECLARE_THROW_SCOPE(lexicalGlobalObject->vm());
    throwScope.assertNoException();

    // Note that we use IDLDOMString here rather than IDLByteString: while headers
    //  should be ASCII only, we want the headers->fill implementation to discover
    //  and error on invalid names and values
    using TargetType = IDLUnion<IDLSequence<IDLSequence<IDLDOMString>>, IDLRecord<IDLDOMString, IDLDOMString>>;
    using Converter = std::optional<Converter<TargetType>::ReturnType>;

    if (!argument0.value().isUndefined() && !argument0.value().isObject()) {
        Bun__FetchHeaders__throwInvalidInit(lexicalGlobalObject, "headers", argument0_);
        return nullptr;
    }

    auto init = argument0.value().isUndefined() ? Converter() : Converter(convert<TargetType>(*lexicalGlobalObject, argument0.value()));
    RETURN_IF_EXCEPTION(throwScope, nullptr);

    // if the headers are empty, return null
    if (!init) {
        return nullptr;
    }

    // [["", ""]] should be considered empty and return null
    if (std::holds_alternative<Vector<Vector<String>>>(init.value())) {
        const auto& sequence = std::get<Vector<Vector<String>>>(init.value());

        if (sequence.size() == 0) {
            return nullptr;
        }
    } else {
        // {} should be considered empty and return null
        const auto& record = std::get<Vector<KeyValuePair<String, String>>>(init.value());
        if (record.size() == 0) {
            return nullptr;
        }
    }

    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });

    // `fill` doesn't set an exception on the VM if it fails, it returns an
    //  ExceptionOr<void>.  So we need to check for the exception and, if set,
    //  translate it to JSValue and throw it.
    WebCore::propagateException(*lexicalGlobalObject, throwScope, headers->fill(WTF::move(init.value())));

    // If there's an exception, it will be thrown by the above call to fill().
    // in that case, let's also free the headers to make memory leaks harder.
    if (throwScope.exception()) {
        headers->deref();
        return nullptr;
    }

    return headers;
}

JSC::EncodedJSValue WebCore__FetchHeaders__toJS(WebCore::FetchHeaders* headers, JSC::JSGlobalObject* lexicalGlobalObject)
{
    Zig::GlobalObject* globalObject = defaultGlobalObject(lexicalGlobalObject);
    ASSERT_NO_PENDING_EXCEPTION(globalObject);

    bool needsMemoryCost = headers->hasOneRef();

    JSValue value = WebCore::toJS(lexicalGlobalObject, globalObject, headers);

    if (needsMemoryCost) {
        JSFetchHeaders* jsHeaders = uncheckedDowncast<JSFetchHeaders>(value);
        jsHeaders->computeMemoryCost();
    }

    return JSC::JSValue::encode(value);
}

JSC::EncodedJSValue WebCore__FetchHeaders__clone(WebCore::FetchHeaders* headers, JSC::JSGlobalObject* arg1)
{
    auto throwScope = DECLARE_THROW_SCOPE(arg1->vm());
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(arg1);
    auto* clone = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });
    WebCore::propagateException(*arg1, throwScope, clone->fill(*headers));
    return JSC::JSValue::encode(WebCore::toJSNewlyCreated(arg1, globalObject, WTF::move(clone)));
}

WebCore::FetchHeaders* WebCore__FetchHeaders__cloneThis(WebCore::FetchHeaders* headers, JSC::JSGlobalObject* lexicalGlobalObject)
{
    auto throwScope = DECLARE_THROW_SCOPE(lexicalGlobalObject->vm());
    auto* clone = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });
    WebCore::propagateException(*lexicalGlobalObject, throwScope, clone->fill(*headers));
    return clone;
}

bool WebCore__FetchHeaders__fastHas_(WebCore::FetchHeaders* arg0, unsigned char HTTPHeaderName1)
{
    return arg0->fastHas(static_cast<HTTPHeaderName>(HTTPHeaderName1));
}

void WebCore__FetchHeaders__copyTo(WebCore::FetchHeaders* headers, StringPointer* names, StringPointer* values, unsigned char* buf)
{
    auto iter = headers->createIterator(false);
    unsigned int i = 0;

    for (auto pair = iter.next(); pair; pair = iter.next()) {
        const auto name = pair->key;
        const auto value = pair->value;

        ASSERT_WITH_MESSAGE(name.length(), "Header name must not be empty");

        if (name.is8Bit() && name.containsOnlyASCII()) {
            const auto nameSpan = name.span8();
            memcpy(&buf[i], nameSpan.data(), nameSpan.size());
            *names = { i, name.length() };
            i += name.length();
        } else {
            ASSERT_WITH_MESSAGE(name.containsOnlyASCII(), "Header name must be ASCII. This should already be validated before calling this function.");
            WTF::UTF8CString nameCString = makeUTF8CString(name);
            memcpy(&buf[i], nameCString.legacyCStringPointer(), nameCString.length());
            *names = { i, static_cast<uint32_t>(nameCString.length()) };
            i += static_cast<uint32_t>(nameCString.length());
        }

        if (value.length() > 0) {
            if (value.is8Bit()) {
                const auto valueSpan = value.span8();
                memcpy(&buf[i], valueSpan.data(), valueSpan.size());
                *values = { i, value.length() };
                i += value.length();
            } else {
                const auto span16 = value.span16();
                for (unsigned j = 0; j < span16.size(); j++) {
                    buf[i + j] = static_cast<unsigned char>(span16[j]);
                }
                *values = { i, value.length() };
                i += value.length();
            }
        } else {
            *values = { i, 0 };
        }

        names++;
        values++;
    }
}
bool WebCore__FetchHeaders__count(WebCore::FetchHeaders* headers, uint32_t* count, uint32_t* buf_len)
{
    uint32_t entries = 0;
    size_t bytes = 0;
    auto add = [&](const String& name, const String& value) {
        // copyTo's iterator passes over a null value.
        if (value.isNull())
            return;
        entries++;
        // copyTo isomorphic-encodes: one byte per code unit.
        bytes += name.length() + value.length();
    };
    auto& map = headers->internalHeaders();
    for (auto& header : map.commonHeaders())
        add(WTF::httpHeaderNameStringImpl(header.key), header.value);
    for (auto& header : map.uncommonHeaders())
        add(header.key, header.value);
    for (auto& cookie : map.getSetCookieHeaders())
        add(WTF::httpHeaderNameStringImpl(HTTPHeaderName::SetCookie), cookie);

    if (bytes > std::numeric_limits<uint32_t>::max())
        return false;
    *count = entries;
    *buf_len = static_cast<uint32_t>(bytes);
    return true;
}

typedef struct ZigSliceString {
    const unsigned char* ptr;
    size_t len;
} ZigSliceString;

typedef struct PicoHTTPHeader {
    ZigSliceString name;
    ZigSliceString value;
} PicoHTTPHeader;

typedef struct PicoHTTPHeaders {
    const PicoHTTPHeader* ptr;
    size_t len;
} PicoHTTPHeaders;

WebCore::FetchHeaders* WebCore__FetchHeaders__createFromPicoHeaders_(const void* arg1)
{
    PicoHTTPHeaders pico_headers = *reinterpret_cast<const PicoHTTPHeaders*>(arg1);
    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });

    if (pico_headers.len > 0) {
        HTTPHeaderMap map = HTTPHeaderMap();

        size_t end = pico_headers.len;

        for (size_t j = 0; j < end; j++) {
            PicoHTTPHeader header = pico_headers.ptr[j];
            if (header.name.len == 0)
                continue;

            StringView nameView = StringView(std::span { reinterpret_cast<const char*>(header.name.ptr), header.name.len });

            std::span<Latin1Character> data;
            auto value = String::createUninitialized(header.value.len, data);
            if (header.value.len > 0)
                memcpy(data.data(), header.value.ptr, header.value.len);

            HTTPHeaderName name;

            // memory safety: the header names must be cloned if they're not statically known
            // the value must also be cloned
            // isolatedCopy() doesn't actually clone, it's only for threadlocal isolation
            if (WebCore::findHTTPHeaderName(nameView, name)) {
                map.add(name, value);
            } else {
                // the case where we do not need to clone the name
                // when the header name is already present in the list
                // we don't have that information here, so map.addUncommonHeaderCloneName exists
                map.addUncommonHeaderCloneName(nameView, value);
            }
        }

        headers->setInternalHeaders(WTF::move(map));
    }
    return headers;
}
WebCore::FetchHeaders* WebCore__FetchHeaders__createFromUWS(void* arg1)
{
    uWS::HttpRequest req = *reinterpret_cast<uWS::HttpRequest*>(arg1);

    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });

    HTTPHeaderMap map = HTTPHeaderMap();

    for (const auto& header : req) {
        StringView nameView = StringView(std::span { reinterpret_cast<const Latin1Character*>(header.first.data()), header.first.length() });
        std::span<Latin1Character> data;
        auto value = String::createUninitialized(header.second.length(), data);
        if (header.second.length() > 0)
            memcpy(data.data(), header.second.data(), header.second.length());

        HTTPHeaderName name;

        if (WebCore::findHTTPHeaderName(nameView, name)) {
            map.add(name, WTF::move(value));
        } else {
            map.addUncommonHeader(nameView.toString().isolatedCopy(), WTF::move(value));
        }
    }
    headers->setInternalHeaders(WTF::move(map));
    return headers;
}
WebCore::FetchHeaders* WebCore__FetchHeaders__createFromH3(void* arg1)
{
    auto* req = reinterpret_cast<uWS::Http3Request*>(arg1);

    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });

    HTTPHeaderMap map = HTTPHeaderMap();
    req->forEachHeader([&](std::string_view name, std::string_view val) {
        StringView nameView = StringView(std::span { reinterpret_cast<const Latin1Character*>(name.data()), name.length() });
        std::span<Latin1Character> data;
        auto value = String::createUninitialized(val.length(), data);
        if (val.length() > 0)
            memcpy(data.data(), val.data(), val.length());

        HTTPHeaderName hn;
        if (WebCore::findHTTPHeaderName(nameView, hn)) {
            map.add(hn, WTF::move(value));
        } else {
            map.addUncommonHeader(nameView.toString().isolatedCopy(), WTF::move(value));
        }
    });
    headers->setInternalHeaders(WTF::move(map));
    return headers;
}
void WebCore__FetchHeaders__deref(WebCore::FetchHeaders* arg0)
{
    arg0->deref();
}

WebCore::FetchHeaders* WebCore__FetchHeaders__createValueNotJS(JSC::JSGlobalObject* arg0, StringPointer* arg1, StringPointer* arg2, const ZigString* arg3, uint32_t count)
{
    auto throwScope = DECLARE_THROW_SCOPE(arg0->vm());
    Vector<KeyValuePair<String, String>> pairs;
    pairs.reserveCapacity(count);
    ZigString buf = *arg3;
    for (uint32_t i = 0; i < count; i++) {
        WTF::String name = Zig::toStringCopy(buf, arg1[i]);
        WTF::String value = arg2[i].len == 0 ? WTF::emptyString() : Zig::toStringCopy(buf, arg2[i]);
        pairs.unsafeAppendWithoutCapacityCheck(KeyValuePair<String, String>(name, value));
    }

    auto* headers = new WebCore::FetchHeaders({ WebCore::FetchHeaders::Guard::None, {} });
    WebCore::propagateException(*arg0, throwScope, headers->fill(WebCore::FetchHeaders::Init(WTF::move(pairs))));
    if (throwScope.exception()) {
        headers->deref();
        return nullptr;
    }
    return headers;
}

JSC::EncodedJSValue WebCore__FetchHeaders__createValue(JSC::JSGlobalObject* arg0, StringPointer* arg1, StringPointer* arg2, const ZigString* arg3, uint32_t count)
{
    auto throwScope = DECLARE_THROW_SCOPE(arg0->vm());
    Vector<KeyValuePair<String, String>> pairs;
    pairs.reserveCapacity(count);
    ZigString buf = *arg3;
    for (uint32_t i = 0; i < count; i++) {
        WTF::String name = Zig::toStringCopy(buf, arg1[i]);
        WTF::String value = arg2[i].len == 0 ? WTF::emptyString() : Zig::toStringCopy(buf, arg2[i]);
        pairs.unsafeAppendWithoutCapacityCheck(KeyValuePair<String, String>(name, value));
    }

    Ref<WebCore::FetchHeaders> headers = WebCore::FetchHeaders::create();
    WebCore::propagateException(*arg0, throwScope, headers->fill(WebCore::FetchHeaders::Init(WTF::move(pairs))));

    JSValue value = WebCore::toJSNewlyCreated(arg0, static_cast<Zig::GlobalObject*>(arg0), WTF::move(headers));

    JSFetchHeaders* fetchHeaders = uncheckedDowncast<JSFetchHeaders>(value);
    fetchHeaders->computeMemoryCost();
    return JSC::JSValue::encode(fetchHeaders);
}

void WebCore__FetchHeaders__get_(WebCore::FetchHeaders* headers, const ZigString* arg1, ZigString* arg2, JSC::JSGlobalObject* global)
{
    auto throwScope = DECLARE_THROW_SCOPE(global->vm());
    auto result = headers->get(Zig::toString(*arg1));
    if (result.hasException())
        WebCore::propagateException(*global, throwScope, result.releaseException());
    else
        *arg2 = Zig::toZigString(result.releaseReturnValue());
}
bool WebCore__FetchHeaders__has(WebCore::FetchHeaders* headers, const ZigString* arg1, JSC::JSGlobalObject* global)
{
    auto throwScope = DECLARE_THROW_SCOPE(global->vm());
    auto result = headers->has(Zig::toString(*arg1));
    if (result.hasException()) {
        WebCore::propagateException(*global, throwScope, result.releaseException());
        return false;
    } else
        return result.releaseReturnValue();
}
extern "C" void WebCore__FetchHeaders__put(WebCore::FetchHeaders* headers, HTTPHeaderName name, const ZigString* arg2, JSC::JSGlobalObject* global)
{
    auto throwScope = DECLARE_THROW_SCOPE(global->vm());
    throwScope.assertNoException(); // can't throw an exception when there's already one.
    WebCore::propagateException(*global, throwScope, headers->set(name, arg2->len == 0 ? WTF::emptyString() : Zig::toStringCopy(*arg2)));
}
void WebCore__FetchHeaders__remove(WebCore::FetchHeaders* headers, const ZigString* arg1, JSC::JSGlobalObject* global)
{
    auto throwScope = DECLARE_THROW_SCOPE(global->vm());
    WebCore::propagateException(*global, throwScope,
        headers->remove(Zig::toString(*arg1)));
}

void WebCore__FetchHeaders__fastRemove_(WebCore::FetchHeaders* headers, unsigned char headerName)
{
    headers->fastRemove(static_cast<WebCore::HTTPHeaderName>(headerName));
}

void WebCore__FetchHeaders__fastGet_(WebCore::FetchHeaders* headers, unsigned char headerName, ZigString* arg2)
{
    auto str = headers->fastGet(static_cast<WebCore::HTTPHeaderName>(headerName));
    if (!str) {
        return;
    }

    *arg2 = Zig::toZigString(str);
}

WebCore::DOMURL* WebCore__DOMURL__cast_(JSC::EncodedJSValue JSValue0, JSC::VM* vm)
{
    return WebCoreCast<WebCore::JSDOMURL, WebCore::DOMURL>(JSValue0);
}

[[ZIG_EXPORT(nothrow)]] void WebCore__DOMURL__href_(WebCore::DOMURL* domURL, ZigString* arg1)
{
    const WTF::URL& href = domURL->href();
    *arg1 = Zig::toZigString(href.string());
}
[[ZIG_EXPORT(nothrow)]] void WebCore__DOMURL__pathname_(WebCore::DOMURL* domURL, ZigString* arg1)
{
    const WTF::URL& href = domURL->href();
    const WTF::StringView& pathname = href.path();
    *arg1 = Zig::toZigString(pathname);
}

BunString WebCore__DOMURL__fileSystemPath(WebCore::DOMURL* arg0, int* errorCode)
{
    const WTF::URL& url = arg0->href();
    if (url.protocolIsFile()) {
#if !OS(WINDOWS)
        if (!url.host().isEmpty()) {
            *errorCode = 1;
            return BunString { BunStringTag::Dead, nullptr };
        }
#endif
        if (url.path().containsIgnoringASCIICase("%2f"_s)) {
            *errorCode = 2;
            return BunString { BunStringTag::Dead, nullptr };
        }
#if OS(WINDOWS)
        if (url.path().containsIgnoringASCIICase("%5c"_s)) {
            *errorCode = 2;
            return BunString { BunStringTag::Dead, nullptr };
        }
#endif
        return Bun::toStringRef(url.fileSystemPath());
    }
    *errorCode = 3;
    return BunString { BunStringTag::Dead, nullptr };
}

// Taken from unwrapBoxedPrimitive in JSONObject.cpp in WebKit
extern "C" JSC::EncodedJSValue JSC__JSValue__unwrapBoxedPrimitive(JSGlobalObject* globalObject, EncodedJSValue encodedValue)
{
    JSValue value = JSValue::decode(encodedValue);

    if (!value.isObject()) {
        return JSValue::encode(value);
    }

    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    JSObject* object = asObject(value);

    if (object->inherits<NumberObject>()) {
        double number = object->toNumber(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        return JSValue::encode(jsNumber(number));
    }
    if (object->inherits<StringObject>()) {
        JSString* string = object->toString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        return JSValue::encode(string);
    }
    if (object->inherits<BooleanObject>() || object->inherits<BigIntObject>())
        return JSValue::encode(uncheckedDowncast<JSWrapperObject>(object)->internalValue());

    return JSValue::encode(object);
}

extern "C" JSC::EncodedJSValue ZigString__toJSONObject(const ZigString* strPtr, JSC::JSGlobalObject* globalObject)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    auto str = strPtr->len ? Zig::toString(*strPtr) : emptyString();
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());

    if (str.isNull()) {
        // isNull() will be true for empty strings and for strings which are too long.
        // So we need to check the length is plausibly due to a long string.
        if (strPtr->len > Bun__stringSyntheticAllocationLimit || strPtr->len > WTF::String::MaxLength) {
            scope.throwException(globalObject, Bun::createError(globalObject, Bun::ErrorCode::ERR_STRING_TOO_LONG, "Cannot parse a JSON string longer than 2147483647 characters"_s));
            return {};
        }
    }

    auto topExceptionScope = DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm());
    JSValue result = JSONParseWithException(globalObject, str);

    if (!result && !topExceptionScope.exception())
        scope.throwException(globalObject, createSyntaxError(globalObject, "Failed to parse JSON"_s));

    if (topExceptionScope.exception()) {
        auto* exception = topExceptionScope.exception();
        topExceptionScope.clearExceptionExceptTermination();
        return JSC::JSValue::encode(exception->value());
    }

    return JSValue::encode(result);
}

// We used to just throw "Out of memory" as a regular Error with that string.
//
// But JSC has some different handling for out of memory errors. So we should
// make it look like what JSC does.
void JSGlobalObject__throwOutOfMemoryError(JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    throwOutOfMemoryError(globalObject, scope);
}

JSC::EncodedJSValue JSGlobalObject__createOutOfMemoryError(JSC::JSGlobalObject* globalObject)
{
    JSObject* exception = createOutOfMemoryError(globalObject);
    return JSValue::encode(exception);
}

// Walk a promise's reaction chain to find the async generators awaiting it,
// and collect them as async StackFrames. Used when an error is created from
// native code at the top of the event loop (e.g. runFromJSThread in node_fs.zig)
// where there's no JS call stack, but the promise being rejected has an await
// chain that tells us where the user's code is.
//
// This replicates the minimal chain-walking from JSC's private
// Interpreter::getAsyncStackTrace for the common case (direct await). Promise
// combinators (all/race/any) are not traced through — we stop at them.
static void collectAsyncStackFramesFromPromise(JSC::VM& vm, JSC::JSCell* owner, JSC::JSPromise* promise, WTF::Vector<JSC::StackFrame>& results, size_t maxStackSize)
{
    if (!JSC::Options::useAsyncStackTrace() || !promise)
        return;

    JSC::AssertNoGC assertNoGC;

    auto dynamicCastValue = []<typename T>(JSC::JSValue v, T** out) -> bool {
        if (!v || !v.isCell())
            return false;
        *out = dynamicDowncast<T>(v.asCell());
        return *out != nullptr;
    };

    // Walk reaction->context → generator. If context is not a generator (e.g.
    // thenable-chain from `return promise` without await inside an async
    // function), follow reaction->promise() to the next promise in the chain.
    // Cap hops to avoid pathological chains.
    auto getAwaitingGenerator = [&](JSC::JSPromise* p) -> JSC::JSAsyncFunctionGenerator* {
        for (unsigned hops = 0; p && hops < 32; hops++) {
            if (p->status() != JSC::JSPromise::Status::Pending)
                return nullptr;
            JSC::JSValue reactionsValue = p->payloadCell();
            JSC::JSPromiseReaction* reaction = nullptr;
            if (!dynamicCastValue(reactionsValue, &reaction))
                return nullptr;
            JSC::JSValue context = JSC::JSPromiseReaction::tryGetContext(reactionsValue);
            JSC::InternalFieldTuple* tuple = nullptr;
            if (dynamicCastValue(context, &tuple))
                context = tuple->getInternalField(0);
            JSC::JSAsyncFunctionGenerator* generator = nullptr;
            if (dynamicCastValue(context, &generator))
                return generator;
            // No generator in context — follow the thenable chain to the
            // promise this reaction resolves/rejects.
            if (!dynamicCastValue(reaction->promise(), &p))
                return nullptr;
        }
        return nullptr;
    };

    auto appendFrame = [&](JSC::JSAsyncFunctionGenerator* generator) {
        JSC::JSFunction* asyncFunction = nullptr;
        if (!dynamicCastValue(generator->next(), &asyncFunction))
            return;
        if (asyncFunction->isHostOrPrivateBuiltinFunction())
            return;
        JSC::FunctionExecutable* executable = asyncFunction->jsExecutable();
        if (!executable)
            return;
        if (JSC::CodeBlock* codeBlock = executable->codeBlockForCall()) {
            JSC::BytecodeIndex bytecodeIndex = generator->resumeBytecodeIndex(*codeBlock).value_or(JSC::BytecodeIndex(0));
            results.append(JSC::StackFrame(vm, owner, asyncFunction, codeBlock, bytecodeIndex, /* isAsyncFrame */ true));
        } else {
            results.append(JSC::StackFrame(vm, owner, asyncFunction, /* isAsyncFrame */ true));
        }
    };

    JSC::JSAsyncFunctionGenerator* gen = getAwaitingGenerator(promise);
    while (gen && results.size() < maxStackSize) {
        appendFrame(gen);
        JSC::JSPromise* returnPromise = nullptr;
        if (!dynamicCastValue(gen->context(), &returnPromise))
            break;
        gen = getAwaitingGenerator(returnPromise);
    }
}

extern "C" void Bun__attachAsyncStackFromPromise(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue errorValue, JSC::JSPromise* promise)
{
    auto& vm = JSC::getVM(globalObject);
    auto* instance = dynamicDowncast<JSC::ErrorInstance>(JSC::JSValue::decode(errorValue));
    if (!instance || !promise)
        return;

    // Don't overwrite an existing stack trace. User-provided errors (e.g. via
    // StreamError.JSValue or Body.ValueError.JSValue) may already have a
    // meaningful synchronous stack from where they were created. Also skip if
    // .stack was already accessed — setStackFrames after materialization
    // would desync m_stackTrace from the cached property.
    if (instance->hasMaterializedErrorInfo())
        return;
    if (auto* existing = instance->stackTrace(); existing && !existing->isEmpty())
        return;

    size_t limit = globalObject->stackTraceLimit().value_or(10);
    if (!limit)
        return;

    WTF::Vector<JSC::StackFrame> frames;
    collectAsyncStackFramesFromPromise(vm, instance, promise, frames, limit);
    if (frames.isEmpty())
        return;

    instance->setStackFrames(vm, WTF::move(frames));
}

static JSC::EncodedJSValue systemErrorToErrorInstance(const SystemError* arg0, JSC::JSGlobalObject* globalObject, ErrorType errorType)
{
    SystemError err = *arg0;

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    WTF::String message = WTF::emptyString();
    if (err.message.tag != BunStringTag::Empty) {
        message = err.message.toWTFString();
    }

    auto& names = WebCore::builtinNames(vm);

    JSC::JSObject* result = createError(globalObject, errorType, message);

    auto clientData = WebCore::clientData(vm);

    if (err.code.tag != BunStringTag::Empty) {
        JSC::JSValue code = Bun::toJS(globalObject, err.code);
        if (scope.exception()) {
            scope.clearException();
        } else {
            result->putDirect(vm, clientData->builtinNames().codePublicName(), code, JSC::PropertyAttribute::DontDelete | 0);
        }
    }

    if (err.path.tag != BunStringTag::Empty) {
        JSC::JSValue path = Bun::toJS(globalObject, err.path);
        if (scope.exception()) {
            scope.clearException();
        } else {
            result->putDirect(vm, clientData->builtinNames().pathPublicName(), path, JSC::PropertyAttribute::DontDelete | 0);
        }
    }

    if (err.dest.tag != BunStringTag::Empty) {
        JSC::JSValue dest = Bun::toJS(globalObject, err.dest);
        if (scope.exception()) {
            scope.clearException();
        } else {
            result->putDirect(vm, clientData->builtinNames().destPublicName(), dest, JSC::PropertyAttribute::DontDelete | 0);
        }
    }

    if (err.fd >= 0) {
        JSC::JSValue fd = jsNumber(err.fd);
        result->putDirect(vm, names.fdPublicName(), fd, JSC::PropertyAttribute::DontDelete | 0);
    }

    if (err.syscall.tag != BunStringTag::Empty) {
        JSC::JSValue syscall = Bun::toJS(globalObject, err.syscall);
        if (scope.exception()) {
            scope.clearException();
        } else {
            result->putDirect(vm, names.syscallPublicName(), syscall, JSC::PropertyAttribute::DontDelete | 0);
        }
    }

    if (err.hostname.tag != BunStringTag::Empty) {
        JSC::JSValue hostname = Bun::toJS(globalObject, err.hostname);
        if (scope.exception()) {
            scope.clearException();
        } else {
            result->putDirect(vm, names.hostnamePublicName(), hostname, JSC::PropertyAttribute::DontDelete | 0);
        }
    }

    result->putDirect(vm, names.errnoPublicName(), jsNumber(err.errno_), JSC::PropertyAttribute::DontDelete | 0);

    return JSC::JSValue::encode(result);
}

JSC::EncodedJSValue SystemError__toErrorInstance(const SystemError* arg0, JSC::JSGlobalObject* globalObject)
{
    return systemErrorToErrorInstance(arg0, globalObject, ErrorType::Error);
}

JSC::EncodedJSValue SystemError__toTypeErrorInstance(const SystemError* arg0, JSC::JSGlobalObject* globalObject)
{
    return systemErrorToErrorInstance(arg0, globalObject, ErrorType::TypeError);
}

JSC::EncodedJSValue SystemError__toErrorInstanceWithInfoObject(const SystemError* arg0, JSC::JSGlobalObject* globalObject)
{
    SystemError err = *arg0;

    auto& vm = JSC::getVM(globalObject);

    auto codeString = err.code.toWTFString();
    auto syscallString = err.syscall.toWTFString();
    auto messageString = err.message.toWTFString();

    auto message = makeString("A system error occurred: "_s, syscallString, " returned "_s, codeString, " ("_s, messageString, ")"_s);

    JSC::JSObject* result = JSC::ErrorInstance::create(vm, JSC::ErrorInstance::createStructure(vm, globalObject, globalObject->errorPrototype()), message, {});
    JSC::JSObject* info = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype(), 0);

    auto clientData = WebCore::clientData(vm);

    result->putDirect(vm, vm.propertyNames->name, jsString(vm, String("SystemError"_s)), JSC::PropertyAttribute::DontEnum | 0);
    result->putDirect(vm, clientData->builtinNames().codePublicName(), jsString(vm, String("ERR_SYSTEM_ERROR"_s)), JSC::PropertyAttribute::DontEnum | 0);

    info->putDirect(vm, clientData->builtinNames().codePublicName(), jsString(vm, codeString), JSC::PropertyAttribute::DontDelete | 0);

    result->putDirect(vm, JSC::Identifier::fromString(vm, "info"_s), info, JSC::PropertyAttribute::DontDelete | 0);

    auto syscallJsString = jsString(vm, syscallString);
    result->putDirect(vm, clientData->builtinNames().syscallPublicName(), syscallJsString, JSC::PropertyAttribute::DontDelete | 0);
    info->putDirect(vm, clientData->builtinNames().syscallPublicName(), syscallJsString, JSC::PropertyAttribute::DontDelete | 0);

    info->putDirect(vm, clientData->builtinNames().codePublicName(), jsString(vm, codeString), JSC::PropertyAttribute::DontDelete | 0);
    info->putDirect(vm, vm.propertyNames->message, jsString(vm, messageString), JSC::PropertyAttribute::DontDelete | 0);

    info->putDirect(vm, clientData->builtinNames().errnoPublicName(), jsNumber(err.errno_), JSC::PropertyAttribute::DontDelete | 0);
    result->putDirect(vm, clientData->builtinNames().errnoPublicName(), jsNumber(err.errno_), JSC::PropertyAttribute::DontDelete | 0);

    return JSC::JSValue::encode(result);
}

JSC::EncodedJSValue
JSC__JSObject__create(JSC::JSGlobalObject* globalObject, size_t initialCapacity, void* arg2,
    void (*ArgFn3)(void* arg0, JSC::JSObject* arg1, JSC::JSGlobalObject* arg2))
{
    JSC::JSObject* object = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype(), std::min(static_cast<unsigned>(initialCapacity), JSFinalObject::maxInlineCapacity));

    ArgFn3(arg2, object, globalObject);

    return JSC::JSValue::encode(object);
}

bool JSC__JSValue__hasOwnPropertyValue(JSC::EncodedJSValue value, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue ownKey)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    auto* object = uncheckedDowncast<JSC::JSObject>(JSC::JSValue::decode(value));
    auto propertyKey = JSC::JSValue::decode(ownKey).toPropertyKey(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    const bool result = JSC::objectPrototypeHasOwnProperty(globalObject, object, propertyKey);
    RETURN_IF_EXCEPTION(scope, {});

    return result;
}

JSC::EncodedJSValue JSC__JSValue__createEmptyObjectWithNullPrototype(JSC::JSGlobalObject* globalObject)
{
    return JSValue::encode(
        JSC::constructEmptyObject(globalObject->vm(), globalObject->nullPrototypeObjectStructure()));
}

JSC::EncodedJSValue JSC__JSValue__createEmptyObject(JSC::JSGlobalObject* globalObject,
    size_t initialCapacity)
{
    return JSC::JSValue::encode(
        JSC::constructEmptyObject(globalObject, globalObject->objectPrototype(), std::min(static_cast<unsigned int>(initialCapacity), JSFinalObject::maxInlineCapacity)));
}

extern "C" uint64_t Bun__Blob__getSizeForBindings(void* blob);

double JSC__JSValue__getLengthIfPropertyExistsInternal(JSC::EncodedJSValue value, JSC::JSGlobalObject* globalObject)
{
    JSC::JSValue jsValue = JSC::JSValue::decode(value);
    if (!jsValue || !jsValue.isCell())
        return 0;
    JSCell* cell = jsValue.asCell();
    JSC::JSType type = cell->type();

    switch (static_cast<uint8_t>(type)) {
    case JSC::JSType::StringType:
        return static_cast<double>(jsValue.toString(globalObject)->length());
    case JSC::JSType::ArrayType:
        return static_cast<double>(uncheckedDowncast<JSC::JSArray>(cell)->length());

    case JSC::JSType::Int8ArrayType:
    case JSC::JSType::Uint8ArrayType:
    case JSC::JSType::Uint8ClampedArrayType:
    case JSC::JSType::Int16ArrayType:
    case JSC::JSType::Uint16ArrayType:
    case JSC::JSType::Int32ArrayType:
    case JSC::JSType::Uint32ArrayType:
    case JSC::JSType::Float16ArrayType:
    case JSC::JSType::Float32ArrayType:
    case JSC::JSType::Float64ArrayType:
    case JSC::JSType::BigInt64ArrayType:
    case JSC::JSType::BigUint64ArrayType:
        return static_cast<double>(uncheckedDowncast<JSC::JSArrayBufferView>(cell)->length());

    case JSC::JSType::JSMapType:
        return static_cast<double>(uncheckedDowncast<JSC::JSMap>(cell)->size());

    case JSC::JSType::JSSetType:
        return static_cast<double>(uncheckedDowncast<JSC::JSSet>(cell)->size());

    case JSC::JSType::JSWeakMapType:
        return static_cast<double>(uncheckedDowncast<JSC::JSWeakMap>(cell)->size());

    case JSC::JSType::ArrayBufferType: {
        auto* arrayBuffer = uncheckedDowncast<JSC::JSArrayBuffer>(cell);
        if (auto* impl = arrayBuffer->impl()) {
            return static_cast<double>(impl->byteLength());
        }

        return 0;
    }

    case JSDOMWrapperType: {
        if (dynamicDowncast<WebCore::JSFetchHeaders>(cell))
            return static_cast<double>(uncheckedDowncast<WebCore::JSFetchHeaders>(cell)->wrapped().size());

        if (auto* blob = dynamicDowncast<WebCore::JSBlob>(cell)) {
            uint64_t size = Bun__Blob__getSizeForBindings(blob->wrapped());
            if (size == std::numeric_limits<uint64_t>::max())
                return std::numeric_limits<double>::max();
            return static_cast<double>(size);
        }
    }

    default: {

        if (auto* object = dynamicDowncast<JSObject>(cell)) {
            auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
            scope.release(); // zig binding handles exceptions
            JSValue lengthValue = object->getIfPropertyExists(globalObject, globalObject->vm().propertyNames->length);
            RETURN_IF_EXCEPTION(scope, 0);
            if (lengthValue) {
                return lengthValue.toNumber(globalObject);
            }
        }
    }
    }

    return std::numeric_limits<double>::infinity();
}

[[ZIG_EXPORT(check_slow)]]
void JSC__JSObject__putRecord(JSC::JSObject* object, JSC::JSGlobalObject* global, ZigString* key, ZigString* values, size_t valuesLen)
{
    auto scope = DECLARE_THROW_SCOPE(global->vm());
    auto ident = Identifier::fromString(global->vm(), Zig::toStringCopy(*key));
    JSC::PropertyDescriptor descriptor;

    descriptor.setEnumerable(1);
    descriptor.setConfigurable(1);
    descriptor.setWritable(1);

    if (valuesLen == 1) {
        descriptor.setValue(JSC::jsString(global->vm(), Zig::toStringCopy(values[0])));
    } else {

        // Pre-convert all strings to JSValues before entering ObjectInitializationScope,
        // since jsString() allocates GC cells which is not allowed inside the scope.
        MarkedArgumentBuffer strings;
        for (size_t i = 0; i < valuesLen; ++i) {
            strings.append(JSC::jsString(global->vm(), Zig::toStringCopy(values[i])));
        }

        JSC::JSArray* array = nullptr;
        {
            JSC::ObjectInitializationScope initializationScope(global->vm());
            if ((array = JSC::JSArray::tryCreateUninitializedRestricted(initializationScope, nullptr, global->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous), valuesLen))) {

                for (size_t i = 0; i < valuesLen; ++i) {
                    array->initializeIndexWithoutBarrier(initializationScope, i, strings.at(i));
                }
            }
        }

        if (!array) {
            JSC::throwOutOfMemoryError(global, scope);
            return;
        }

        descriptor.setValue(array);
    }

    object->methodTable()->defineOwnProperty(object, global, ident, descriptor, true);
    scope.release();
}
void JSC__JSValue__putRecord(JSC::EncodedJSValue objectValue, JSC::JSGlobalObject* global, ZigString* key,
    ZigString* values, size_t valuesLen)
{
    JSC::JSValue objValue = JSC::JSValue::decode(objectValue);
    JSC::JSObject* object = objValue.asCell()->getObject();
    auto scope = DECLARE_THROW_SCOPE(global->vm());
    auto ident = Zig::toIdentifier(*key, global);
    JSC::PropertyDescriptor descriptor;

    descriptor.setEnumerable(1);
    descriptor.setConfigurable(1);
    descriptor.setWritable(1);

    if (valuesLen == 1) {
        descriptor.setValue(JSC::jsString(global->vm(), Zig::toString(values[0])));
    } else {

        // Pre-convert all strings to JSValues before entering ObjectInitializationScope,
        // since jsString() allocates GC cells which is not allowed inside the scope.
        MarkedArgumentBuffer strings;
        for (size_t i = 0; i < valuesLen; ++i) {
            strings.append(JSC::jsString(global->vm(), Zig::toString(values[i])));
        }

        JSC::JSArray* array = nullptr;
        {
            JSC::ObjectInitializationScope initializationScope(global->vm());
            if ((array = JSC::JSArray::tryCreateUninitializedRestricted(
                     initializationScope, nullptr,
                     global->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
                     valuesLen))) {

                for (size_t i = 0; i < valuesLen; ++i) {
                    array->initializeIndexWithoutBarrier(
                        initializationScope, i, strings.at(i));
                }
            }
        }

        if (!array) {
            JSC::throwOutOfMemoryError(global, scope);
            return;
        }

        descriptor.setValue(array);
    }

    object->methodTable()->defineOwnProperty(object, global, ident, descriptor, true);
    scope.release();
}

JSC::JSPromise* JSC__JSValue__asInternalPromise(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    return dynamicDowncast<JSC::JSPromise>(value);
}

JSC::JSPromise* JSC__JSValue__asPromise(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    return dynamicDowncast<JSC::JSPromise>(value);
}

JSC::EncodedJSValue JSC__JSValue__createInternalPromise(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    return JSC::JSValue::encode(JSC::JSPromise::create(vm, globalObject->promiseStructure()));
}

void JSC__JSFunction__optimizeSoon(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);

    JSC::optimizeNextInvocation(value);
}

bool JSC__JSFunction__getSourceCode(JSC::EncodedJSValue JSValue0, ZigString* outSourceCode)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    if (JSC::JSFunction* func = dynamicDowncast<JSC::JSFunction>(value)) {
        auto* sourceCode = func->sourceCode();
        if (sourceCode != nullptr) { // native functions have no source code
            *outSourceCode = Zig::toZigString(sourceCode->view());
            return true;
        }
        return false;
    }

    return false;
}

void JSC__JSValue__jsonStringify(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, uint32_t arg2,
    BunString* arg3)
{
    ASSERT_NO_PENDING_EXCEPTION(arg1);
    auto& vm = JSC::getVM(arg1);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    WTF::String str = JSC::JSONStringify(arg1, value, (unsigned)arg2);
    RETURN_IF_EXCEPTION(scope, );
    *arg3 = Bun::toStringRef(str);
}

// Fast version of JSON.stringify that uses JSC's FastStringifier optimization.
// When space is undefined, JSC uses FastStringifier which is significantly faster
// than the general Stringifier used when space is a number (even 0).
void JSC__JSValue__jsonStringifyFast(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1,
    BunString* arg3)
{
    ASSERT_NO_PENDING_EXCEPTION(arg1);
    auto& vm = JSC::getVM(arg1);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    // Passing jsUndefined() for space triggers JSC's FastStringifier optimization
    WTF::String str = JSC::JSONStringify(arg1, value, JSC::jsUndefined());
    RETURN_IF_EXCEPTION(scope, );
    *arg3 = Bun::toStringRef(str);
}
unsigned char JSC__JSValue__jsType(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue jsValue = JSC::JSValue::decode(JSValue0);
    // if the value is NOT a cell
    // asCell will return an invalid pointer rather than a nullptr
    if (jsValue.isCell())
        return jsValue.asCell()->type();

    return 0;
}

CPP_DECL JSC::JSString* JSC__jsTypeStringForValue(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue value)
{
    JSC::JSValue jsValue = JSC::JSValue::decode(value);
    return jsTypeStringForValue(globalObject, jsValue);
}

JSC::EncodedJSValue JSC__JSPromise__asValue(JSC::JSPromise* arg0, JSC::JSGlobalObject* arg1)
{
    JSValue value = arg0;
    ASSERT_WITH_MESSAGE(!value.isEmpty(), "JSPromise.asValue() called on a empty JSValue");
    ASSERT_WITH_MESSAGE(value.inherits<JSC::JSPromise>(), "JSPromise::asValue() called on a non-promise object");
    return JSC::JSValue::encode(value);
}

JSC::JSPromise* JSC__JSPromise__create(JSC::JSGlobalObject* arg0)
{
    return JSC::JSPromise::create(arg0->vm(), arg0->promiseStructure());
}

// TODO: prevent this from allocating so much memory
void JSC__JSValue___then(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue arg2, Zig::FFIFunction ArgFn3, Zig::FFIFunction ArgFn4)
{

    auto* cell = JSC::JSValue::decode(JSValue0).asCell();

    if (JSC::JSPromise* promise = dynamicDowncast<JSC::JSPromise>(cell)) {
        handlePromise<JSC::JSPromise, false>(promise, arg1, arg2, ArgFn3, ArgFn4);
    }
}

JSC::EncodedJSValue JSC__JSGlobalObject__getCachedObject(JSC::JSGlobalObject* globalObject, const ZigString* arg1)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    WTF::String string = Zig::toString(*arg1);
    auto symbol = vm.privateSymbolRegistry().symbolForKey(string);
    JSC::Identifier ident = JSC::Identifier::fromUid(symbol);
    JSC::JSValue result = globalObject->getIfPropertyExists(globalObject, ident);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(result);
}

JSC::EncodedJSValue JSC__JSGlobalObject__putCachedObject(JSC::JSGlobalObject* globalObject, const ZigString* arg1, JSC::EncodedJSValue JSValue2)
{
    auto& vm = JSC::getVM(globalObject);
    WTF::String string = Zig::toString(*arg1);
    auto symbol = vm.privateSymbolRegistry().symbolForKey(string);
    JSC::Identifier ident = JSC::Identifier::fromUid(symbol);
    globalObject->putDirect(vm, ident, JSC::JSValue::decode(JSValue2), JSC::PropertyAttribute::DontDelete | JSC::PropertyAttribute::DontEnum);
    return JSValue2;
}

void JSC__JSGlobalObject__deleteModuleRegistryEntry(JSC::JSGlobalObject* global, ZigString* arg1)
{
    const JSC::Identifier identifier = Zig::toIdentifier(*arg1, global);
    global->moduleLoader()->removeEntry(identifier);
#if ENABLE(AOT)
    if (global->vm().hasCompiledCode()) {
        if (auto file = Bun::compiledModuleForPath(identifier.string())) {
            JSC::AOT::evictAtNextLoad(global, *file);
            JSC::AOT::evictLoadedModules(global);
        }
    }
#endif
}

extern "C" void Bun__noteIdleGCRequested();

void JSC__VM__setStartupJITDeferralScale(JSC::VM* vm, double scale)
{
    vm->setStartupJITDeferralScale(scale);
}

void JSC__VM__collectAsync(JSC::VM* vm)
{
    JSC::JSLockHolder lock(*vm);
    vm->heap.collectAsync();
}

void JSC__VM__collectAsyncFull(JSC::VM* vm)
{
    Bun__noteIdleGCRequested();
    JSC::JSLockHolder lock(*vm);
    vm->heap.collectAsync(JSC::CollectionScope::Full);
}

extern "C" bool JSC__VM__hasExecutionTimeLimit(JSC::VM* vm)
{
    JSC::JSLockHolder locker(vm);
    if (vm->watchdog()) {
        return vm->watchdog()->hasTimeLimit();
    }

    return false;
}

size_t JSC__VM__heapSize(JSC::VM* arg0)
{
    return arg0->heap.size();
}

bool JSC__JSValue__isStrictEqual(JSC::EncodedJSValue l, JSC::EncodedJSValue r, JSC::JSGlobalObject* globalObject)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    RELEASE_AND_RETURN(scope, JSC::JSValue::strictEqual(globalObject, JSC::JSValue::decode(l), JSC::JSValue::decode(r)));
}

bool JSC__JSValue__isSameValue(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1,
    JSC::JSGlobalObject* globalObject)
{
    JSC::JSValue left = JSC::JSValue::decode(JSValue0);
    JSC::JSValue right = JSC::JSValue::decode(JSValue1);
    return JSC::sameValue(globalObject, left, right);
}

bool JSC__JSValue__deepEquals(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<false, false, false>(JSValue0, JSValue1, globalObject);
}

bool JSC__JSValue__jestDeepEquals(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<false, true, false>(JSValue0, JSValue1, globalObject);
}

bool JSC__JSValue__strictDeepEquals(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<true, false, false>(JSValue0, JSValue1, globalObject);
}

bool JSC__JSValue__jestStrictDeepEquals(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<true, true, false>(JSValue0, JSValue1, globalObject);
}

bool Bun__deepEqualsNodeStrict(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<true, false, true>(JSValue0, JSValue1, globalObject);
}

bool Bun__deepEqualsNodeStrictSkipProto(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return deepEqualsWrapperImpl<true, false, true, true>(JSValue0, JSValue1, globalObject);
}

#undef IMPL_DEEP_EQUALS_WRAPPER

bool JSC__JSValue__jestDeepMatch(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject, bool replacePropsWithAsymmetricMatchers)
{
    JSValue obj = JSValue::decode(JSValue0);
    JSValue subset = JSValue::decode(JSValue1);

    ThrowScope scope = DECLARE_THROW_SCOPE(globalObject->vm());

    std::set<EncodedJSValue> objVisited;
    std::set<EncodedJSValue> subsetVisited;
    MarkedArgumentBuffer gcBuffer;
    RELEASE_AND_RETURN(scope, Bun__deepMatch<true>(obj, &objVisited, subset, &subsetVisited, globalObject, scope, &gcBuffer, replacePropsWithAsymmetricMatchers, false));
}

extern "C" bool JSC__JSValue__jestDeepMatchCopy(
    JSC::EncodedJSValue objValue,
    JSC::EncodedJSValue subsetValue,
    JSC::JSGlobalObject* globalObject,
    bool stopOnMismatch,
    JSC::EncodedJSValue* outCopy)
{
    JSValue obj = JSValue::decode(objValue);
    JSValue subset = JSValue::decode(subsetValue);
    ThrowScope scope = DECLARE_THROW_SCOPE(globalObject->vm());
    Vector<DeepMatchCopyEntry, 16> active;
    MarkedArgumentBuffer gcBuffer;
    bool allMatched = true;
    JSObject* copy = Bun__deepMatchCopyImpl(obj, subset, globalObject, scope, active, gcBuffer, stopOnMismatch, allMatched);
    RETURN_IF_EXCEPTION(scope, false);
    if (copy && outCopy)
        *outCopy = JSValue::encode(copy);
    return allMatched;
}

extern "C" bool Bun__JSValue__isAsyncContextFrame(JSC::EncodedJSValue value)
{
    return dynamicDowncast<AsyncContextFrame>(JSValue::decode(value)) != nullptr;
}

extern "C" bool Bun__JSValue__isFromRetiredTestIsolationRealm(JSC::EncodedJSValue v)
{
    return Bun::isFromRetiredTestIsolationRealm(JSC::JSValue::decode(v));
}

extern "C" JSC::EncodedJSValue Bun__JSValue__call(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue object,
    JSC::EncodedJSValue thisObject, size_t argumentCount,
    const JSC::EncodedJSValue* arguments)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    ASSERT_WITH_MESSAGE(!vm.isCollectorBusyOnCurrentThread(), "Cannot call function inside a finalizer or while GC is running on same thread.");

    JSC::JSValue jsObject = JSValue::decode(object);
    ASSERT_WITH_MESSAGE(jsObject, "Cannot call function with JSValue zero.");

    if (Bun::isFromRetiredTestIsolationRealm(jsObject)) [[unlikely]] {
        RETURN_IF_EXCEPTION(scope, {});
        return JSValue::encode(jsUndefined());
    }

    JSC::JSValue jsThisObject = JSValue::decode(thisObject);

    JSValue restoreAsyncContext;
    InternalFieldTuple* asyncContextData = nullptr;
    if (auto* wrapper = dynamicDowncast<AsyncContextFrame>(jsObject)) {
        jsObject = uncheckedDowncast<JSC::JSFunction>(wrapper->callback.get());
        asyncContextData = globalObject->m_asyncContextData.get();
        restoreAsyncContext = asyncContextData->getInternalField(0);
        asyncContextData->putInternalField(vm, 0, wrapper->context.get());
    }

    if (!jsThisObject)
        jsThisObject = globalObject->globalThis();

    JSC::MarkedArgumentBuffer argList;
    argList.ensureCapacity(argumentCount);
    for (size_t i = 0; i < argumentCount; i++) {

#if ASSERT_ENABLED
        ASSERT_WITH_MESSAGE(!JSValue::decode(arguments[i]).isEmpty(), "arguments[%lu] is JSValue.zero. This will cause a crash.", i);
        if (JSC::JSValue::decode(arguments[i]).isCell()) {
            JSC::Integrity::auditCellFully(vm, JSC::JSValue::decode(arguments[i]).asCell());
        }
#endif
        argList.append(JSC::JSValue::decode(arguments[i]));
    }

#if ASSERT_ENABLED
    if (jsObject.isCell())
        JSC::Integrity::auditCellFully(vm, jsObject.asCell());
#endif

    auto callData = getCallData(jsObject);

    if (callData.type == JSC::CallData::Type::None) [[unlikely]] {
        if (asyncContextData)
            asyncContextData->putInternalField(vm, 0, restoreAsyncContext);
        throwException(globalObject, scope, createNotAFunctionError(globalObject, jsObject));
        return {};
    }

    auto result = JSC::profiledCall(globalObject, ProfilingReason::API, jsObject, callData, jsThisObject, argList);

    if (asyncContextData) {
        asyncContextData->putInternalField(vm, 0, restoreAsyncContext);
    }

    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(result);
}

JSC::EncodedJSValue JSObjectCallAsFunctionReturnValueHoldingAPILock(JSContextRef ctx, JSObjectRef object,
    JSObjectRef thisObject,
    size_t argumentCount,
    const JSValueRef* arguments)
{
    JSC::JSGlobalObject* globalObject = toJS(ctx);
    auto& vm = JSC::getVM(globalObject);

    JSC::JSLockHolder lock(vm);

#if ASSERT_ENABLED
    // This is a redundant check, but we add it to make the error message clearer.
    ASSERT_WITH_MESSAGE(!vm.isCollectorBusyOnCurrentThread(), "Cannot call function inside a finalizer or while GC is running on same thread.");
#endif

    if (!object)
        return {};

    JSC::JSObject* jsObject = toJS(object);
    JSC::JSObject* jsThisObject = toJS(thisObject);

    if (!jsThisObject)
        jsThisObject = globalObject->globalThis();

    JSC::MarkedArgumentBuffer argList;
    for (size_t i = 0; i < argumentCount; i++)
        argList.append(toJS(globalObject, arguments[i]));

    auto callData = getCallData(jsObject);
    if (callData.type == JSC::CallData::Type::None)
        return {};

    NakedPtr<JSC::Exception> returnedException = nullptr;
    auto result = call(globalObject, jsObject, callData, jsThisObject, argList, returnedException);

    if (returnedException.get()) {
        return JSC::JSValue::encode(returnedException.get());
    }

    return JSC::JSValue::encode(result);
}

// CPP_DECL size_t JSC__PropertyNameArray__length(JSC__PropertyNameArray* arg0);
// CPP_DECL const JSC__PropertyName*
// JSC__PropertyNameArray__next(JSC__PropertyNameArray* arg0, size_t arg1);
// CPP_DECL void JSC__PropertyNameArray__release(JSC__PropertyNameArray* arg0);
size_t JSC__JSObject__getArrayLength(JSC::JSObject* arg0) { return arg0->getArrayLength(); }

JSC::EncodedJSValue JSC__JSObject__getIndex(JSC::EncodedJSValue jsValue, JSC::JSGlobalObject* globalObject,
    uint32_t index)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    auto scope = DECLARE_THROW_SCOPE(getVM(globalObject));
    auto* object = JSC::JSValue::decode(jsValue).toObject(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    auto value = object->getIndex(globalObject, index);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(value);
}

JSC::EncodedJSValue JSC__JSValue__getDirectIndex(JSC::EncodedJSValue jsValue, JSC::JSGlobalObject* arg1,
    uint32_t arg3)
{
    JSC::JSObject* object = JSC::JSValue::decode(jsValue).getObject();
    return JSC::JSValue::encode(object->getDirectIndex(arg1, arg3));
}

JSC::EncodedJSValue JSC__JSObject__getDirect(JSC::JSObject* arg0, JSC::JSGlobalObject* arg1,
    const ZigString* arg2)
{
    return JSC::JSValue::encode(arg0->getDirect(arg1->vm(), Zig::toIdentifier(*arg2, arg1)));
}
void JSC__JSObject__putDirect(JSC::JSObject* arg0, JSC::JSGlobalObject* arg1, const ZigString* key,
    JSC::EncodedJSValue value)
{
    auto prop = Zig::toIdentifier(*key, arg1);

    arg0->putDirect(arg1->vm(), prop, JSC::JSValue::decode(value));
}

#pragma mark - JSC::JSCell

JSC::JSObject* JSC__JSCell__getObject(JSC::JSCell* arg0)
{
    return arg0->getObject();
}
unsigned char JSC__JSCell__getType(JSC::JSCell* arg0) { return arg0->type(); }

JSC::JSObject* JSC__JSCell__toObject(JSC::JSCell* cell, JSC::JSGlobalObject* globalObject)
{
    return cell->toObject(globalObject);
}

#pragma mark - JSC::JSString

void JSC__JSString__toZigString(JSC::JSString* arg0, JSC::JSGlobalObject* arg1, ZigString* arg2)
{
    auto value = arg0->value(arg1);
    *arg2 = Zig::toZigString(value.data.impl());

    // We don't need to assert here because ->value returns a reference to the same string as the one owned by the JSString.
}

bool JSC__JSString__eql(const JSC::JSString* arg0, JSC::JSGlobalObject* obj, JSC::JSString* arg2)
{
    return arg0->equal(obj, arg2);
}
bool JSC__JSString__is8Bit(const JSC::JSString* arg0) { return arg0->is8Bit(); };
size_t JSC__JSString__length(const JSC::JSString* arg0) { return arg0->length(); }

JSC::JSObject* JSC__JSString__toObject(JSC::JSString* arg0, JSC::JSGlobalObject* arg1)
{
    return arg0->toObject(arg1);
}

// How many pieces the rope has. 0 for no rope or a substring (resolving it copies nothing), more than `capacity` pieces, or a surrogate pair that may be split.
uint32_t JSC__JSString__leavesOfRope(const JSC::JSString* string, BunString* leaves, uint32_t capacity)
{
    if (!string->isRope() || string->isSubstring())
        return 0;
    static_assert(JSC::JSRopeString::CompactFibers::offsetOfLength() == 0 && JSC::JSRopeString::s_maxInternalRopeLength == 3);
    // Not a LeafIterator over the whole rope, which goes all the way down a deep one for its first piece.
    WTF::Vector<const JSC::JSString*, 16> pending;
    pending.append(string);
    uint32_t count = 0;
    while (!pending.isEmpty()) {
        // Each pending string has at least one piece.
        if (count + pending.size() > capacity)
            return 0;
        const JSC::JSString* next = pending.takeLast();
        if (next->isRope() && !next->isSubstring()) {
            auto* cell = std::bit_cast<const uint8_t*>(next);
            auto* fibers = std::bit_cast<const JSC::JSRopeString::CompactFibers*>(cell + JSC::JSRopeString::offsetOfLength());
            auto fiber0 = *std::bit_cast<const uintptr_t*>(cell + JSC::JSString::offsetOfValue()) & JSC::JSRopeString::stringMask;
            for (const JSC::JSString* fiber : { fibers->fiber2(), fibers->fiber1(), std::bit_cast<JSC::JSString*>(fiber0) }) {
                if (fiber)
                    pending.append(fiber);
            }
            continue;
        }
        WTF::StringView leaf = JSC::JSRopeString::LeafIterator { next }.next();
        if (!pending.isEmpty() && !leaf.isEmpty() && U16_IS_LEAD(leaf[leaf.length() - 1]))
            return 0;
        leaves[count++] = Bun::toStringView(leaf);
    }
    return count;
}

// Another one after each collection. Until then, no string is made at the address of another.
uint32_t JSC__JSString__addressVersion(const JSC::JSString* string)
{
    return string->vm().heap.objectSpace().newlyAllocatedVersion();
}

#pragma mark - JSC::JSModuleLoader

// JSC::EncodedJSValue
// JSC__JSModuleLoader__dependencyKeysIfEvaluated(JSC__JSModuleLoader* arg0,
// JSC::JSGlobalObject* arg1, JSC__JSModuleRecord* arg2) {
//     arg2->depen
// }
extern "C" JSC::JSPromise* JSModuleLoader__import(JSC::JSGlobalObject* globalObject, const BunString* moduleNameStr)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    auto* promise = JSC::importModule(globalObject, JSC::Identifier::fromString(vm, moduleNameStr->toWTFString()), JSC::Identifier(), nullptr, nullptr);

    EXCEPTION_ASSERT(!!scope.exception() == !promise);
    return promise;
}

JSC::EncodedJSValue JSC__JSModuleLoader__evaluate(JSC::JSGlobalObject* globalObject, const unsigned char* arg1,
    size_t arg2, const unsigned char* originUrlPtr, size_t originURLLen, const unsigned char* referrerUrlPtr, size_t referrerUrlLen,
    JSC::EncodedJSValue JSValue5, JSC::EncodedJSValue* arg6)
{
    WTF::String src = WTF::String::fromUTF8(std::span { arg1, arg2 }).isolatedCopy();
    WTF::URL origin = WTF::URL::fileURLWithFileSystemPath(WTF::String::fromUTF8(std::span { originUrlPtr, originURLLen })).isolatedCopy();
    WTF::URL referrer = WTF::URL::fileURLWithFileSystemPath(WTF::String::fromUTF8(std::span { referrerUrlPtr, referrerUrlLen })).isolatedCopy();

    auto& vm = JSC::getVM(globalObject);

    JSC::SourceCode sourceCode = JSC::makeSource(
        src, JSC::SourceOrigin { origin }, JSC::SourceTaintedOrigin::Untainted, origin.fileSystemPath(),
        WTF::TextPosition(), JSC::SourceProviderSourceType::Module);
    globalObject->moduleLoader()->provideFetch(globalObject, JSC::Identifier::fromString(vm, origin.fileSystemPath()), JSC::ScriptFetchParameters::Type::JavaScript, WTF::move(sourceCode));
    auto* promise = JSC::importModule(globalObject, JSC::Identifier::fromString(vm, origin.fileSystemPath()), JSC::Identifier::fromString(vm, referrer.fileSystemPath()), nullptr, nullptr);

    auto scope = DECLARE_THROW_SCOPE(vm);

    if (scope.exception()) [[unlikely]] {
        promise->rejectWithCaughtException(vm, scope);
    }

    auto status = promise->status();

    if (status == JSC::JSPromise::Status::Fulfilled) {
        return JSC::JSValue::encode(promise->result());
    } else if (status == JSC::JSPromise::Status::Rejected) {
        *arg6 = JSC::JSValue::encode(promise->result());
        return JSC::JSValue::encode(JSC::jsUndefined());
    } else {
        return JSC::JSValue::encode(promise);
    }
}

[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue ReadableStream__empty(Zig::GlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto clientData = WebCore::clientData(vm);
    auto* function = globalObject->getDirect(vm, clientData->builtinNames().createEmptyReadableStreamPrivateName()).getObject();
    JSValue emptyStream = JSC::call(globalObject, function, JSC::ArgList(), "ReadableStream.create"_s);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(emptyStream);
}

[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue ReadableStream__errored(Zig::GlobalObject* globalObject, JSC::EncodedJSValue encodedReason)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto clientData = WebCore::clientData(vm);
    auto* function = globalObject->getDirect(vm, clientData->builtinNames().createEmptyReadableStreamPrivateName()).getObject();
    MarkedArgumentBuffer args;
    args.append(JSC::jsBoolean(true));
    args.append(JSC::JSValue::decode(encodedReason));
    JSValue erroredStream = JSC::call(globalObject, function, args, "ReadableStream.create"_s);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(erroredStream);
}

[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue ReadableStream__textStream(Zig::GlobalObject* globalObject, JSC::EncodedJSValue streamValue)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto clientData = WebCore::clientData(vm);
    auto* function = globalObject->getDirect(vm, clientData->builtinNames().readableStreamTextStreamPrivateName()).getObject();
    JSC::MarkedArgumentBuffer args;
    args.append(JSC::JSValue::decode(streamValue));
    JSValue textStream = JSC::call(globalObject, function, args, "ReadableStream.textStream"_s);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(textStream);
}

[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue ReadableStream__used(Zig::GlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto clientData = WebCore::clientData(vm);
    auto* function = globalObject->getDirect(vm, clientData->builtinNames().createUsedReadableStreamPrivateName()).getObject();
    JSValue usedStream = JSC::call(globalObject, function, JSC::ArgList(), "ReadableStream.create"_s);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(usedStream);
}

[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue ReadableStream__locked(Zig::GlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto clientData = WebCore::clientData(vm);
    auto* function = globalObject->getDirect(vm, clientData->builtinNames().createUsedReadableStreamPrivateName()).getObject();
    JSC::MarkedArgumentBuffer args;
    args.append(JSC::jsBoolean(false));
    JSValue lockedStream = JSC::call(globalObject, function, args, "ReadableStream.create"_s);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(lockedStream);
}

JSC::EncodedJSValue JSC__JSValue__createRangeError(const ZigString* message, const ZigString* arg1,
    JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    ZigString code = *arg1;
    JSC::JSObject* rangeError = Zig::getRangeErrorInstance(message, globalObject).asCell()->getObject();

    if (code.len > 0) {
        auto clientData = WebCore::clientData(vm);
        JSC::JSValue codeValue = Zig::toJSString(code, globalObject);
        rangeError->putDirect(vm, clientData->builtinNames().codePublicName(), codeValue,
            JSC::PropertyAttribute::ReadOnly | 0);
    }

    return JSC::JSValue::encode(rangeError);
}

JSC::EncodedJSValue JSC__JSValue__createTypeError(const ZigString* message, const ZigString* arg1,
    JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    ZigString code = *arg1;
    JSC::JSObject* typeError = Zig::getTypeErrorInstance(message, globalObject).asCell()->getObject();

    if (code.len > 0) {
        auto clientData = WebCore::clientData(vm);
        JSC::JSValue codeValue = Zig::toJSString(code, globalObject);
        typeError->putDirect(vm, clientData->builtinNames().codePublicName(), codeValue, 0);
    }

    return JSC::JSValue::encode(typeError);
}

JSC::EncodedJSValue JSC__JSValue__fromEntries(JSC::JSGlobalObject* globalObject, ZigString* keys,
    ZigString* values, size_t initialCapacity, bool clone)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    if (initialCapacity == 0) {
        return JSC::JSValue::encode(JSC::constructEmptyObject(globalObject));
    }

    JSC::JSObject* object = JSC::constructEmptyObject(globalObject, globalObject->objectPrototype(), std::min(static_cast<unsigned int>(initialCapacity), JSFinalObject::maxInlineCapacity));

    if (!clone) {
        for (size_t i = 0; i < initialCapacity; ++i) {
            object->putDirect(
                vm, JSC::PropertyName(JSC::Identifier::fromString(vm, Zig::toString(keys[i]))),
                Zig::toJSStringGC(values[i], globalObject), 0);
            RETURN_IF_EXCEPTION(scope, {});
        }
    } else {
        for (size_t i = 0; i < initialCapacity; ++i) {
            object->putDirect(vm, JSC::PropertyName(Zig::toIdentifier(keys[i], globalObject)),
                Zig::toJSStringGC(values[i], globalObject), 0);
            RETURN_IF_EXCEPTION(scope, {});
        }
    }

    return JSC::JSValue::encode(object);
}

JSC::EncodedJSValue JSC__JSValue__keys(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue objectValue)
{
    auto& vm = JSC::getVM(globalObject);

    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::JSObject* object = JSC::JSValue::decode(objectValue).toObject(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    RELEASE_AND_RETURN(scope, JSValue::encode(ownPropertyKeys(globalObject, object, PropertyNameMode::Strings, DontEnumPropertiesMode::Exclude)));
}

JSC::EncodedJSValue JSC__JSValue__values(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue objectValue)
{
    auto& vm = JSC::getVM(globalObject);
    JSValue value = JSValue::decode(objectValue);

    return JSValue::encode(JSC::objectValues(vm, globalObject, value));
}

bool JSC__JSValue__asArrayBuffer(
    JSC::EncodedJSValue encodedValue,
    JSC::JSGlobalObject* globalObject,
    Bun__ArrayBuffer* out)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    JSC::JSValue value = JSC::JSValue::decode(encodedValue);
    if (!value || !value.isCell()) [[unlikely]] {
        return false;
    }

    auto type = value.asCell()->type();
    void* data = nullptr;

    switch (type) {
    case JSC::JSType::Uint8ArrayType:
    case JSC::JSType::Int8ArrayType:
    case JSC::JSType::DataViewType:
    case JSC::JSType::Uint8ClampedArrayType:
    case JSC::JSType::Int16ArrayType:
    case JSC::JSType::Uint16ArrayType:
    case JSC::JSType::Int32ArrayType:
    case JSC::JSType::Uint32ArrayType:
    case JSC::JSType::Float16ArrayType:
    case JSC::JSType::Float32ArrayType:
    case JSC::JSType::Float64ArrayType:
    case JSC::JSType::BigInt64ArrayType:
    case JSC::JSType::BigUint64ArrayType: {
        JSC::JSArrayBufferView* view = uncheckedDowncast<JSC::JSArrayBufferView>(value);
        data = view->vector();
        out->len = view->length();
        out->byte_len = view->byteLength();
        out->cell_type = type;
        out->shared = view->isShared();
        out->resizable = view->isResizableOrGrowableShared();
        break;
    }
    case JSC::JSType::ArrayBufferType: {
        JSC::ArrayBuffer* buffer = uncheckedDowncast<JSC::JSArrayBuffer>(value)->impl();
        data = buffer->data();
        out->len = buffer->byteLength();
        out->byte_len = buffer->byteLength();
        out->cell_type = JSC::JSType::ArrayBufferType;
        out->shared = buffer->isShared();
        out->resizable = buffer->isResizableOrGrowableShared();
        break;
    }
    case JSC::JSType::ObjectType:
    case JSC::JSType::FinalObjectType: {
        if (JSC::JSArrayBufferView* view = dynamicDowncast<JSC::JSArrayBufferView>(value)) {
            data = view->vector();
            out->len = view->length();
            out->byte_len = view->byteLength();
            out->cell_type = view->type();
            out->shared = view->isShared();
            out->resizable = view->isResizableOrGrowableShared();
        } else if (JSC::JSArrayBuffer* jsBuffer = dynamicDowncast<JSC::JSArrayBuffer>(value)) {
            JSC::ArrayBuffer* buffer = jsBuffer->impl();
            if (!buffer)
                return false;
            data = buffer->data();
            out->len = buffer->byteLength();
            out->byte_len = buffer->byteLength();
            out->cell_type = JSC::JSType::ArrayBufferType;
            out->shared = buffer->isShared();
            out->resizable = buffer->isResizableOrGrowableShared();
        } else {
            return false;
        }
        break;
    }
    default: {
        return false;
    }
    }
    out->_value = JSValue::encode(value);
    out->ptr = static_cast<char*>(data);
    return true;
}

// Pin/unpin the backing ArrayBuffer of a JSArrayBuffer or JSArrayBufferView so
// transfer()/detach() throw while a native borrower holds a slice into it.
// `pin` is a no-op on SharedArrayBuffer (already non-detachable). Returns
// false if `value` has no ArrayBuffer impl.
static JSC::ArrayBuffer* arrayBufferImpl(JSC::JSValue value)
{
    if (auto* jb = dynamicDowncast<JSC::JSArrayBuffer>(value))
        return jb->impl();
    if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value))
        return view->possiblySharedBuffer();
    return nullptr;
}
enum class PinKind : uint8_t { None = 0,
    Pinned = 1,
    Held = 2 };
static PinKind pinStorage(JSC::JSValue value)
{
    JSC::ArrayBuffer* buf = nullptr;
    if (auto* jb = dynamicDowncast<JSC::JSArrayBuffer>(value))
        buf = jb->impl();
    else if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value)) {
        if (view->isDetached())
            return PinKind::None;
        buf = view->possiblySharedBuffer();
    }
    if (!buf || buf->isDetached())
        return PinKind::None;
    if (!buf->isShared())
        buf->pin();
    return PinKind::Pinned;
}
CPP_DECL uint8_t JSC__JSValue__pinArrayBuffer(JSC::EncodedJSValue v)
{
    return static_cast<uint8_t>(pinStorage(JSC::JSValue::decode(v)));
}
CPP_DECL void JSC__JSValue__unpinArrayBuffer(JSC::EncodedJSValue v)
{
    // Reached from finalizers during GC sweep, where classInfo() (and so any
    // dynamicDowncast) is forbidden; dispatch on JSType like JSC::Weak<T>::get().
    auto value = JSC::JSValue::decode(v);
    if (!value.isCell())
        return;
    JSC::JSCell* cell = value.asCell();
    JSC::JSType type = cell->type();
    JSC::ArrayBuffer* buf = nullptr;
    if (type == JSC::ArrayBufferType)
        buf = static_cast<JSC::JSArrayBuffer*>(cell)->impl();
    else if (type == JSC::DataViewType)
        buf = static_cast<JSC::JSDataView*>(cell)->possiblySharedBuffer();
    else if (JSC::isTypedArrayType(type)) {
        auto* view = static_cast<JSC::JSArrayBufferView*>(cell);
        if (!view->isDetached()) {
            if (JSC::isWastefulTypedArray(view->mode()) && view->butterfly())
                buf = view->butterfly()->indexingHeader()->arrayBuffer();
            else if (view->isResizableOrGrowableShared() && view->hasArrayBuffer())
                buf = view->possiblySharedBuffer();
        }
    }
    if (buf && !buf->isShared())
        buf->unpin();
}
CPP_DECL bool JSC__JSValue__canBeFreedWhilePinned(JSC::EncodedJSValue v)
{
    auto value = JSC::JSValue::decode(v);
    JSC::ArrayBuffer* buf = nullptr;
    if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value))
        buf = view->hasArrayBuffer() ? view->possiblySharedBuffer() : nullptr;
    else if (auto* jb = dynamicDowncast<JSC::JSArrayBuffer>(value))
        buf = jb->impl();
    return buf && !buf->isShared() && (buf->isResizableOrGrowableShared() || buf->isWasmMemory());
}
CPP_DECL bool JSC__JSValue__isWasmMemory(JSC::EncodedJSValue v)
{
    if (auto* buf = arrayBufferImpl(JSC::JSValue::decode(v)))
        return buf->isWasmMemory();
    return false;
}

CPP_DECL JSC::EncodedJSValue JSC__JSValue__findWasmMemory(JSC::EncodedJSValue v, size_t* out_offset)
{
#if ENABLE(WEBASSEMBLY)
    auto value = JSC::JSValue::decode(v);
    auto* buf = arrayBufferImpl(value);
    if (!buf || !buf->isWasmMemory() || buf->isShared())
        return {};
    auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value);
    *out_offset = view ? view->byteOffset() : 0;

    auto* space = value.asCell()->vm().heap.webAssemblyMemorySpace<JSC::SubspaceAccess::OnMainThread>();
    JSC::JSWebAssemblyMemory* found = nullptr;
    space->forEachDirectory([](JSC::BlockDirectory& directory) { directory.stopAllocating(); });
    space->forEachLiveCell([&](JSC::HeapCell* cell, JSC::HeapCell::Kind) {
        auto* memory = static_cast<JSC::JSWebAssemblyMemory*>(static_cast<JSC::JSCell*>(cell));
        if (memory->basePointer() == buf->data())
            found = memory;
    });
    space->forEachDirectory([](JSC::BlockDirectory& directory) { directory.resumeAllocating(); });
    return JSC::JSValue::encode(found);
#else
    UNUSED_PARAM(v);
    UNUSED_PARAM(out_offset);
    return {};
#endif
}

CPP_DECL void JSC__JSValue__arrayBufferExtent(JSC::EncodedJSValue v, uint8_t** out_ptr, size_t* out_len)
{
    auto value = JSC::JSValue::decode(v);
    if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value)) {
        if (!view->isOutOfBounds()) {
            *out_ptr = static_cast<uint8_t*>(view->vector());
            *out_len = view->byteLength();
            return;
        }
    } else if (auto* jb = dynamicDowncast<JSC::JSArrayBuffer>(value)) {
        auto* buf = jb->impl();
        if (buf && !buf->isDetached()) {
            *out_ptr = static_cast<uint8_t*>(buf->data());
            *out_len = buf->byteLength();
            return;
        }
    }
#if ENABLE(WEBASSEMBLY)
    else if (auto* memory = dynamicDowncast<JSC::JSWebAssemblyMemory>(value)) {
        *out_ptr = static_cast<uint8_t*>(memory->basePointer());
        *out_len = memory->memory().size();
        return;
    }
#endif
    *out_ptr = nullptr;
    *out_len = 0;
}

// Borrow `v`'s byte storage for off-thread reading. Splits out only the
// `FastTypedArray` case from `pinArrayBuffer`, because that's the one mode
// where `possiblySharedBuffer()` actually COPIES data
// (`ArrayBuffer::tryCreate(span())`) — and it's ≤ fastSizeLimit elements, so
// the caller dupes instead. Every other mode either already has a real
// ArrayBuffer or, for `OversizeTypedArray`, is ADOPTED in-place by
// `slowDownAndWasteMemory()` (`ArrayBuffer::createAdopted` — wraps the
// existing fastMalloc pointer; zero byte copy, just a wrapper + butterfly
// alloc), so `possiblySharedBuffer()` + `pin()` is the right and cheap thing.
// Oversize MUST be pinned: once adopted (which JS can trigger via `.buffer`
// at any moment) it becomes detachable, and a `transfer()` would free the
// storage the worker is reading.
//
//   0  Detached/null — nothing to read.
//   1  `FastTypedArray` — ≤ fastSizeLimit elements, GC-movable. Caller
//      should dupe `out_ptr[0..out_len]`; no unpin.
//   2  Everything else — `pin()`ed via `possiblySharedBuffer()`; caller
//      MUST `unpinArrayBuffer(v)` when done.
//
// `out_ptr`/`out_len` describe the VIEW's byte range (offset+length).
CPP_DECL int32_t JSC__JSValue__borrowBytesForOffThread(JSC::EncodedJSValue v, const uint8_t** out_ptr, size_t* out_len)
{
    auto value = JSC::JSValue::decode(v);
    if (auto* view = dynamicDowncast<JSC::JSArrayBufferView>(value)) {
        if (view->isDetached()) return 0;
        if (view->mode() == JSC::FastTypedArray) {
            *out_ptr = static_cast<const uint8_t*>(view->vector());
            *out_len = view->byteLength();
            return 1;
        }
        // Oversize/Wasteful/DataView: possiblySharedBuffer() is either a
        // getter or an in-place adopt (Oversize → createAdopted) — never a
        // byte copy past this point. vector() is read AFTER because adoption
        // can in principle repoint m_vector (it doesn't today, but the API
        // contract allows it).
        auto* buf = view->possiblySharedBuffer();
        if (!buf) return 0;
        buf->pin();
        *out_ptr = static_cast<const uint8_t*>(view->vector());
        *out_len = view->byteLength();
        return 2;
    }
    if (auto* jb = dynamicDowncast<JSC::JSArrayBuffer>(value)) {
        auto* buf = jb->impl();
        if (!buf || buf->isDetached()) return 0;
        buf->pin();
        *out_ptr = static_cast<const uint8_t*>(buf->data());
        *out_len = buf->byteLength();
        return 2;
    }
    return 0;
}

CPP_DECL JSC::EncodedJSValue JSC__JSValue__createEmptyArray(JSC::JSGlobalObject* arg0, size_t length)
{
    return JSC::JSValue::encode(JSC::constructEmptyArray(arg0, nullptr, length));
}
CPP_DECL void JSC__JSValue__putIndex(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, uint32_t arg2, JSC::EncodedJSValue JSValue3)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    JSC::JSValue value2 = JSC::JSValue::decode(JSValue3);
    JSC::JSArray* array = uncheckedDowncast<JSC::JSArray>(value);
    array->putDirectIndex(arg1, arg2, value2);
}

CPP_DECL void JSC__JSValue__push(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue3)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    JSC::JSValue value2 = JSC::JSValue::decode(JSValue3);
    JSC::JSArray* array = uncheckedDowncast<JSC::JSArray>(value);
    array->push(arg1, value2);
}

JSC::EncodedJSValue JSC__JSGlobalObject__createAggregateError(JSC::JSGlobalObject* globalObject,
    const JSValue* errors, size_t errors_count,
    const ZigString* arg3)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    WTF::String message = Zig::toString(*arg3);
    JSC::JSValue cause = JSC::jsUndefined();
    JSC::JSArray* array = nullptr;
    {
        JSC::ObjectInitializationScope initializationScope(vm);
        if ((array = JSC::JSArray::tryCreateUninitializedRestricted(
                 initializationScope, nullptr,
                 globalObject->arrayStructureForIndexingTypeDuringAllocation(JSC::ArrayWithContiguous),
                 errors_count))) {

            for (size_t i = 0; i < errors_count; ++i) {
                array->initializeIndexWithoutBarrier(initializationScope, i, errors[i]);
            }
        }
    }
    if (!array) {
        JSC::throwOutOfMemoryError(globalObject, scope);
        return {};
    }

    JSC::Structure* errorStructure = globalObject->errorStructure(JSC::ErrorType::AggregateError);

    RELEASE_AND_RETURN(scope, JSC::JSValue::encode(JSC::createAggregateError(vm, errorStructure, array, message, cause, nullptr, JSC::TypeNothing, false)));
}
JSC::EncodedJSValue JSC__JSGlobalObject__createAggregateErrorWithArray(JSC::JSGlobalObject* global, JSC::JSArray* array, BunString message, JSValue cause)
{
    auto& vm = JSC::getVM(global);
    JSC::Structure* errorStructure = global->errorStructure(JSC::ErrorType::AggregateError);
    WTF::String messageString = message.toWTFString();
    return JSC::JSValue::encode(JSC::createAggregateError(vm, errorStructure, array, messageString, cause, nullptr, JSC::TypeNothing, false));
}

JSC::EncodedJSValue ZigString__toAtomicValue(const ZigString* arg0, JSC::JSGlobalObject* arg1)
{
    if (arg0->len == 0) {
        return JSC::JSValue::encode(JSC::jsEmptyString(arg1->vm()));
    }

    if (isTaggedUTF16Ptr(arg0->ptr)) {
        if (auto impl = WTF::AtomStringImpl::lookUp(std::span { reinterpret_cast<const char16_t*>(untag(arg0->ptr)), arg0->len })) {
            return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::String(WTF::move(impl))));
        }
    } else {
        if (auto impl = WTF::AtomStringImpl::lookUp(std::span { byteCast<Latin1Character>(untag(arg0->ptr)), arg0->len })) {
            return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::String(WTF::move(impl))));
        }
    }

    return JSC::JSValue::encode(JSC::jsString(arg1->vm(), makeAtomString(Zig::toStringCopy(*arg0))));
}

JSC::EncodedJSValue ZigString__to16BitValue(const ZigString* arg0, JSC::JSGlobalObject* arg1)
{
    auto str = WTF::String::fromUTF8(std::span { arg0->ptr, arg0->len });
    return JSC::JSValue::encode(JSC::jsString(arg1->vm(), str));
}

JSC::EncodedJSValue ZigString__toExternalU16(const uint16_t* arg0, size_t len, JSC::JSGlobalObject* global)
{
    if (len == 0) {
        return JSC::JSValue::encode(JSC::jsEmptyString(global->vm()));
    }

    auto ref = String(ExternalStringImpl::create({ reinterpret_cast<const char16_t*>(arg0), len }, reinterpret_cast<void*>(const_cast<uint16_t*>(arg0)), free_global_string));

    return JSC::JSValue::encode(JSC::jsString(global->vm(), WTF::move(ref)));
}

// This must be a globally allocated string
[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue ZigString__toExternalValue(const ZigString* arg0, JSC::JSGlobalObject* arg1)
{
    ZigString str = *arg0;
    if (str.len == 0) {
        return JSC::JSValue::encode(JSC::jsEmptyString(arg1->vm()));
    }
    if (Zig::isTaggedUTF16Ptr(str.ptr)) {
        auto ref = String(ExternalStringImpl::create({ reinterpret_cast<const char16_t*>(Zig::untag(str.ptr)), str.len }, Zig::untagVoid(str.ptr), free_global_string));
        return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::move(ref)));
    } else {
        auto ref = String(ExternalStringImpl::create({ byteCast<Latin1Character>(Zig::untag(str.ptr)), str.len }, Zig::untagVoid(str.ptr), free_global_string));
        return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::move(ref)));
    }
}

VirtualMachine* JSC__JSGlobalObject__bunVM(JSC::JSGlobalObject* arg0)
{
    return reinterpret_cast<VirtualMachine*>(WebCore::clientData(arg0->vm())->bunVM);
}

JSC::EncodedJSValue ZigString__toValueGC(const ZigString* arg0, JSC::JSGlobalObject* arg1)
{
    return JSC::JSValue::encode(JSC::jsString(arg1->vm(), Zig::toStringCopy(*arg0)));
}

void JSC__JSValue__toZigString(JSC::EncodedJSValue JSValue0, ZigString* arg1, JSC::JSGlobalObject* arg2)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);

    // if (!value.isString()) {
    //   arg1->len = 0;
    //   arg1->ptr = nullptr;
    //   return;
    // }

    auto* strValue = value.toStringOrNull(arg2);

    if (!strValue) [[unlikely]] {
        arg1->len = 0;
        arg1->ptr = nullptr;
        return;
    }

    auto str = strValue->value(arg2);

    if (str->is8Bit()) {
        arg1->ptr = byteCast<uint8_t>(str->span8().data());
    } else {
        arg1->ptr = Zig::taggedUTF16Ptr(str->span16().data());
    }

    arg1->len = str->length();
}

JSC::EncodedJSValue ZigString__external(const ZigString* arg0, JSC::JSGlobalObject* arg1, void* arg2, void (*ArgFn3)(void* arg0, void* arg1, size_t arg2))
{
    ZigString str
        = *arg0;
    if (Zig::isTaggedUTF16Ptr(str.ptr)) {
        return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::String(ExternalStringImpl::create({ reinterpret_cast<const char16_t*>(Zig::untag(str.ptr)), str.len }, arg2, ArgFn3))));
    } else {
        return JSC::JSValue::encode(JSC::jsString(arg1->vm(), WTF::String(ExternalStringImpl::create({ reinterpret_cast<const Latin1Character*>(Zig::untag(str.ptr)), str.len }, arg2, ArgFn3))));
    }
}

JSC::EncodedJSValue ZigString__toExternalValueWithCallback(const ZigString* arg0, JSC::JSGlobalObject* arg1, void (*ArgFn2)(void* arg2, void* arg0, size_t arg1))
{

    ZigString str
        = *arg0;
    if (Zig::isTaggedUTF16Ptr(str.ptr)) {
        return JSC::JSValue::encode(JSC::jsOwnedString(arg1->vm(), WTF::String(ExternalStringImpl::create({ reinterpret_cast<const char16_t*>(Zig::untag(str.ptr)), str.len }, nullptr, ArgFn2))));
    } else {
        return JSC::JSValue::encode(JSC::jsOwnedString(arg1->vm(), WTF::String(ExternalStringImpl::create({ reinterpret_cast<const Latin1Character*>(Zig::untag(str.ptr)), str.len }, nullptr, ArgFn2))));
    }
}

JSC::EncodedJSValue ZigString__toErrorInstance(const ZigString* str, JSC::JSGlobalObject* globalObject)
{
    return JSC::JSValue::encode(Zig::getErrorInstance(str, globalObject));
}

JSC::EncodedJSValue ZigString__toTypeErrorInstance(const ZigString* str, JSC::JSGlobalObject* globalObject)
{
    return JSC::JSValue::encode(Zig::getTypeErrorInstance(str, globalObject));
}

JSC::EncodedJSValue ZigString__toDOMExceptionInstance(const ZigString* str, JSC::JSGlobalObject* globalObject, WebCore::ExceptionCode code)
{
    return JSValue::encode(createDOMException(globalObject, code, toStringCopy(*str)));
}

JSC::EncodedJSValue ZigString__toSyntaxErrorInstance(const ZigString* str, JSC::JSGlobalObject* globalObject)
{
    return JSC::JSValue::encode(Zig::getSyntaxErrorInstance(str, globalObject));
}

JSC::EncodedJSValue ZigString__toRangeErrorInstance(const ZigString* str, JSC::JSGlobalObject* globalObject)
{
    return JSC::JSValue::encode(Zig::getRangeErrorInstance(str, globalObject));
}

static JSC::EncodedJSValue resolverFunctionCallback(JSC::JSGlobalObject* globalObject,
    JSC::CallFrame* callFrame)
{
    return JSC::JSValue::encode(JSC::jsUndefined());
}

JSC::JSPromise*
JSC__JSModuleLoader__loadAndEvaluateModule(JSC::JSGlobalObject* globalObject,
    const BunString* arg1)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    auto name = makeAtomString(arg1->toWTFString());

    auto* promise = JSC::loadAndEvaluateModule(globalObject, name, nullptr, nullptr);
    EXCEPTION_ASSERT(!!promise == !scope.exception());
    return promise;
}
#pragma mark - JSC::JSPromise

void JSC__AnyPromise__wrap(JSC::JSGlobalObject* globalObject, EncodedJSValue encodedPromise, void* ctx, JSC::EncodedJSValue (*func)(void*, JSC::JSGlobalObject*))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    JSValue promiseValue = JSC::JSValue::decode(encodedPromise);
    ASSERT(!promiseValue.isEmpty());

    JSValue result = JSC::JSValue::decode(func(ctx, globalObject));
    if (scope.exception()) [[unlikely]] {
        auto* exception = scope.exception();
        (void)scope.tryClearException();

        if (auto* promise = dynamicDowncast<JSC::JSPromise>(promiseValue)) {
            promise->reject(vm, exception->value());
            RETURN_IF_EXCEPTION(scope, );
            return;
        }

        ASSERT_NOT_REACHED_WITH_MESSAGE("Non-promise value passed to AnyPromise.wrap");
    }

    if (auto* errorInstance = dynamicDowncast<JSC::ErrorInstance>(result)) {
        if (auto* promise = dynamicDowncast<JSC::JSPromise>(promiseValue)) {
            promise->reject(vm, errorInstance);
            RETURN_IF_EXCEPTION(scope, );
            return;
        }

        ASSERT_NOT_REACHED_WITH_MESSAGE("Non-promise value passed to AnyPromise.wrap");
    }

    if (auto* promise = dynamicDowncast<JSC::JSPromise>(promiseValue)) {
        promise->resolve(globalObject, vm, result);
        RETURN_IF_EXCEPTION(scope, );
        return;
    }

    ASSERT_NOT_REACHED_WITH_MESSAGE("Non-promise value passed to AnyPromise.wrap");
}

JSC::EncodedJSValue JSC__JSPromise__wrap(JSC::JSGlobalObject* globalObject, void* ctx, JSC::EncodedJSValue (*func)(void*, JSC::JSGlobalObject*))
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSValue result = JSC::JSValue::decode(func(ctx, globalObject));
    if (scope.exception()) [[unlikely]] {
        auto* exception = scope.exception();
        (void)scope.tryClearException();
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSPromise::rejectedPromise(globalObject, exception->value())));
    }

    if (auto* promise = dynamicDowncast<JSC::JSPromise>(result)) {
        RELEASE_AND_RETURN(scope, JSValue::encode(promise));
    }

    if (JSC::ErrorInstance* err = dynamicDowncast<JSC::ErrorInstance>(result)) {
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSPromise::rejectedPromise(globalObject, err)));
    }

    JSValue resolved = JSC::JSPromise::resolvedPromise(globalObject, result);
    if (scope.exception()) [[unlikely]] {
        auto* exception = scope.exception();
        (void)scope.tryClearException();
        RELEASE_AND_RETURN(scope, JSValue::encode(JSC::JSPromise::rejectedPromise(globalObject, exception->value())));
    }

    RELEASE_AND_RETURN(scope, JSValue::encode(resolved));
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSPromise__reject(JSC::JSPromise* arg0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue JSValue2)
{
    JSValue value = JSC::JSValue::decode(JSValue2);
    ASSERT_WITH_MESSAGE(!value.isEmpty(), "Promise.reject cannot be called with a empty JSValue");
    auto& vm = JSC::getVM(globalObject);
    ASSERT_WITH_MESSAGE(arg0->inherits<JSC::JSPromise>(), "Argument is not a promise");
    ASSERT_WITH_MESSAGE(arg0->status() == JSC::JSPromise::Status::Pending, "Promise is already resolved or rejected");

    JSC::Exception* exception = nullptr;
    if (!value.inherits<JSC::Exception>()) {
        exception = JSC::Exception::create(vm, value, JSC::Exception::StackCaptureAction::CaptureStack);
    } else {
        exception = uncheckedDowncast<JSC::Exception>(value);
    }

    arg0->reject(vm, exception);
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSPromise__rejectAsHandled(JSC::JSPromise* arg0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    ASSERT_WITH_MESSAGE(arg0->inherits<JSC::JSPromise>(), "Argument is not a promise");
    ASSERT_WITH_MESSAGE(arg0->status() == JSC::JSPromise::Status::Pending, "Promise is already resolved or rejected");

    auto& vm = JSC::getVM(arg1);
    arg0->rejectAsHandled(vm, JSC::JSValue::decode(JSValue2));
}

JSC::JSPromise* JSC__JSPromise__rejectedPromise(JSC::JSGlobalObject* arg0, JSC::EncodedJSValue JSValue1)
{
    return JSC::JSPromise::rejectedPromise(arg0, JSC::JSValue::decode(JSValue1));
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSPromise__resolve(JSC::JSPromise* arg0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    JSValue target = JSValue::decode(JSValue2);
    auto& vm = arg1->vm();
    if (vm.hasTerminationRequest() || vm.executionForbidden() || target.isEmpty())
        return;

    ASSERT_WITH_MESSAGE(arg0->inherits<JSC::JSPromise>(), "Argument is not a promise");
    ASSERT_WITH_MESSAGE(arg0->status() == JSC::JSPromise::Status::Pending, "Promise is already resolved or rejected");
    ASSERT(!target.isEmpty());
    ASSERT_WITH_MESSAGE(arg0 != target, "Promise cannot be resolved to itself");

    // Note: the Promise can be another promise. Since we go through the generic promise resolve codepath.
    arg0->resolve(arg1, vm, target);
}

// This implementation closely mimics the one in JSC::JSPromise::resolve
void JSC__JSPromise__resolveOnNextTick(JSC::JSPromise* promise, JSC::JSGlobalObject* lexicalGlobalObject, JSC::EncodedJSValue encoedValue)
{
    return JSC__JSPromise__resolve(promise, lexicalGlobalObject, encoedValue);
}

// Adopt a non-Promise thenable per ES spec: read `.then` once, reject on getter throw,
// return null if not an object or `.then` is not callable, otherwise invoke `then(resolve, reject)`.
JSC::JSPromise* JSC__JSPromise__adoptThenable(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue encodedValue)
{
    auto& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue val = JSValue::decode(encodedValue);
    if (!val.isObject())
        return nullptr;
    JSValue then = val.get(globalObject, vm.propertyNames->then);
    if (scope.exception()) {
        JSValue ex = scope.exception()->value();
        (void)scope.tryClearException();
        return JSC::JSPromise::rejectedPromise(globalObject, ex);
    }
    if (!then.isCallable())
        return nullptr;
    auto* p = JSC::JSPromise::create(vm, globalObject->promiseStructure());
    auto [res, rej] = p->createResolvingFunctions(vm, globalObject);
    auto cd = JSC::getCallData(then);
    MarkedArgumentBuffer args;
    args.append(res);
    args.append(rej);
    JSC::call(globalObject, then, cd, val, args);
    if (scope.exception()) {
        JSValue ex = scope.exception()->value();
        (void)scope.tryClearException();
        auto rejCd = JSC::getCallData(rej);
        MarkedArgumentBuffer rejArgs;
        rejArgs.append(ex);
        JSC::call(globalObject, rej, rejCd, JSC::jsUndefined(), rejArgs);
    }
    return p;
}

bool JSC__JSValue__isAnyError(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);

    JSC::JSCell* cell = value.asCell();
    JSC::JSType type = cell->type();

    if (type == JSC::CellType) {
        return cell->inherits<JSC::Exception>();
    }

    return type == JSC::ErrorInstanceType;
}

// This implementation closely mimics the one in JSC::JSPromise::reject
void JSC__JSPromise__rejectOnNextTickWithHandled(JSC::JSPromise* promise, JSC::JSGlobalObject* lexicalGlobalObject,
    JSC::EncodedJSValue encoedValue, bool handled)
{
    JSC::JSValue value = JSC::JSValue::decode(encoedValue);

    auto& vm = JSC::getVM(lexicalGlobalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    uint32_t flags = promise->flags();
    if (!(flags & JSC::JSPromise::isFirstResolvingFunctionCalledFlag)) {
        if (handled) {
            flags |= JSC::JSPromise::isHandledFlag;
        }

        promise->setFlags(static_cast<uint16_t>(flags | JSC::JSPromise::isFirstResolvingFunctionCalledFlag));
        auto* globalObject = uncheckedDowncast<Zig::GlobalObject>(promise->globalObject());
        auto rejectPromiseFunction = globalObject->rejectPromiseFunction();

        auto asyncContext = globalObject->m_asyncContextData.get()->getInternalField(0);

#if ASSERT_ENABLED
        ASSERT_WITH_MESSAGE(rejectPromiseFunction, "Invalid microtask callback");
        ASSERT_WITH_MESSAGE(!value.isEmpty(), "Invalid microtask value");
#endif

        if (asyncContext.isEmpty()) {
            asyncContext = jsUndefined();
        }

        if (value.isEmpty()) {
            value = jsUndefined();
        }

        // BunPerformMicrotaskJob: rejectPromiseFunction, asyncContext, promise, value
        JSC::QueuedTask task { nullptr, JSC::InternalMicrotask::BunPerformMicrotaskJob, 0, globalObject, rejectPromiseFunction, globalObject->m_asyncContextData.get()->getInternalField(0), promise, value };
        globalObject->vm().queueMicrotask(WTF::move(task));
        RETURN_IF_EXCEPTION(scope, );
    }
}

JSC::JSPromise* JSC__JSPromise__resolvedPromise(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue JSValue1)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSPromise* promise = JSC::JSPromise::create(vm, globalObject->promiseStructure());
    promise->setFlags(static_cast<uint16_t>(JSC::JSPromise::Status::Fulfilled));
    promise->setSlot(vm, JSC::JSValue::decode(JSValue1));
    return promise;
}

[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSPromise__result(JSC::JSPromise* promise, JSC::VM* arg1)
{
    UNUSED_PARAM(arg1);

    // if the promise is rejected we automatically mark it as handled so it
    // doesn't end up in the promise rejection tracker
    switch (promise->status()) {
    case JSC::JSPromise::Status::Rejected: {
        if (!(promise->flags() & JSC::JSPromise::isFirstResolvingFunctionCalledFlag)) {
            promise->markAsHandled();
        }
    }
    // fallthrough intended
    case JSC::JSPromise::Status::Fulfilled: {
        return JSValue::encode(promise->result());
    }
    default:
        return JSValue::encode(JSValue {});
    }
}

[[ZIG_EXPORT(nothrow)]] uint32_t JSC__JSPromise__status(const JSC::JSPromise* arg0)
{
    switch (arg0->status()) {
    case JSC::JSPromise::Status::Pending:
        return 0;
    case JSC::JSPromise::Status::Fulfilled:
        return 1;
    case JSC::JSPromise::Status::Rejected:
        return 2;
    default:
        return 255;
    }
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSPromise__isHandled(const JSC::JSPromise* arg0)
{
    return arg0->isHandled();
}
[[ZIG_EXPORT(nothrow)]] void JSC__JSPromise__setHandled(JSC::JSPromise* promise)
{
    promise->markAsHandled();
}

#pragma mark - JSC::JSInternalPromise (now aliased to JSPromise)

JSC::JSPromise* JSC__JSInternalPromise__create(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    return JSC::JSPromise::create(vm, globalObject->promiseStructure());
}

[[ZIG_EXPORT(check_slow)]]
void JSC__JSInternalPromise__reject(JSC::JSPromise* arg0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue JSValue2)
{
    JSValue value = JSC::JSValue::decode(JSValue2);
    auto& vm = JSC::getVM(globalObject);
    JSC::Exception* exception = nullptr;
    if (!value.inherits<JSC::Exception>()) {
        exception = JSC::Exception::create(vm, value, JSC::Exception::StackCaptureAction::CaptureStack);
    } else {
        exception = uncheckedDowncast<JSC::Exception>(value);
    }

    arg0->reject(vm, exception);
}
void JSC__JSInternalPromise__rejectAsHandled(JSC::JSPromise* arg0,
    JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    auto& vm = JSC::getVM(arg1);
    arg0->rejectAsHandled(vm, JSC::JSValue::decode(JSValue2));
}
void JSC__JSInternalPromise__rejectAsHandledException(JSC::JSPromise* arg0,
    JSC::JSGlobalObject* arg1,
    JSC::Exception* arg2)
{
    auto& vm = JSC::getVM(arg1);
    arg0->rejectAsHandled(vm, arg2);
}

JSC::JSPromise* JSC__JSInternalPromise__rejectedPromise(JSC::JSGlobalObject* arg0,
    JSC::EncodedJSValue JSValue1)
{
    return JSC::JSPromise::rejectedPromise(arg0, JSC::JSValue::decode(JSValue1));
}

[[ZIG_EXPORT(check_slow)]]
void JSC__JSInternalPromise__resolve(JSC::JSPromise* arg0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    arg0->resolve(arg1, arg1->vm(), JSC::JSValue::decode(JSValue2));
}

JSC::JSPromise* JSC__JSInternalPromise__resolvedPromise(JSC::JSGlobalObject* arg0,
    JSC::EncodedJSValue JSValue1)
{
    return JSC::JSPromise::resolvedPromise(arg0, JSC::JSValue::decode(JSValue1));
}

JSC::EncodedJSValue JSC__JSInternalPromise__result(const JSC::JSPromise* arg0)
{
    return JSC::JSValue::encode(arg0->result());
}
uint32_t JSC__JSInternalPromise__status(const JSC::JSPromise* arg0)
{
    switch (arg0->status()) {
    case JSC::JSPromise::Status::Pending:
        return 0;
    case JSC::JSPromise::Status::Fulfilled:
        return 1;
    case JSC::JSPromise::Status::Rejected:
        return 2;
    default:
        return 255;
    }
}
bool JSC__JSInternalPromise__isHandled(const JSC::JSPromise* arg0)
{
    return arg0->isHandled();
}
void JSC__JSInternalPromise__setHandled(JSC::JSPromise* promise, JSC::VM* arg1)
{
    UNUSED_PARAM(arg1);
    promise->markAsHandled();
}

#pragma mark - JSC::JSGlobalObject

JSC::EncodedJSValue JSC__JSGlobalObject__generateHeapSnapshot(JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);

    JSC::JSLockHolder lock(vm);
    // JSC::DeferTermination deferScope(vm);
    auto scope = DECLARE_THROW_SCOPE(vm);

    Bun__Feature__heap_snapshot += 1;

    auto& heapProfiler = vm.ensureHeapProfiler();
    heapProfiler.clearSnapshots();

    JSC::HeapSnapshotBuilder snapshotBuilder(heapProfiler);
    snapshotBuilder.buildSnapshot();

    WTF::String jsonString = snapshotBuilder.json();
    heapProfiler.clearSnapshots();
    if (jsonString.isNull()) [[unlikely]] {
        JSC::throwOutOfMemoryError(globalObject, scope);
        return {};
    }
    JSC::EncodedJSValue result = JSC::JSValue::encode(JSONParse(globalObject, jsonString));
    RETURN_IF_EXCEPTION(scope, {});
    return result;
}

JSC::VM* JSC__JSGlobalObject__vm(JSC::JSGlobalObject* arg0) { return &arg0->vm(); };

void JSC__JSGlobalObject__handleRejectedPromises(JSC::JSGlobalObject* arg0)
{
    return uncheckedDowncast<Zig::GlobalObject>(arg0)->handleRejectedPromises();
}

#pragma mark - JSC::JSValue

JSC::JSString* JSC__JSValue__asString(JSC::EncodedJSValue JSValue0)
{
    auto value = JSC::JSValue::decode(JSValue0);
    return JSC::asString(value);
};

bool JSC__JSValue__eqlCell(JSC::EncodedJSValue JSValue0, JSC::JSCell* arg1)
{
    return JSC::JSValue::decode(JSValue0) == arg1;
};
bool JSC__JSValue__eqlValue(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1)
{
    return JSC::JSValue::decode(JSValue0) == JSC::JSValue::decode(JSValue1);
};
JSC::EncodedJSValue JSC__JSValue__getPrototype(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    auto value = JSC::JSValue::decode(JSValue0);
    return JSC::JSValue::encode(value.getPrototype(arg1));
}
bool JSC__JSValue__isException(JSC::EncodedJSValue JSValue0, JSC::VM* arg1)
{
    return dynamicDowncast<JSC::Exception>(JSC::JSValue::decode(JSValue0)) != nullptr;
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isAnyInt(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isAnyInt();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isBigInt(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isBigInt();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isLiveCell(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    if (!value.isCell())
        return false;
    return !value.asCell()->isPendingDestruction();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isBigInt32(JSC::EncodedJSValue JSValue0)
{
    (void)JSValue0;
    return false;
}

void JSC__JSValue__put(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, const ZigString* arg2, JSC::EncodedJSValue JSValue3)
{
    JSC::JSObject* object = JSC::JSValue::decode(JSValue0).asCell()->getObject();
    object->putDirectMayBeIndex(arg1, Zig::toIdentifier(*arg2, arg1), JSC::JSValue::decode(JSValue3));
}

void JSC__JSValue__putToPropertyKey(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue arg2, JSC::EncodedJSValue arg3)
{
    auto& vm = JSC::getVM(arg1);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto obj = JSValue::decode(JSValue0);
    auto key = JSValue::decode(arg2);
    auto value = JSValue::decode(arg3);
    auto object = obj.asCell()->getObject();
    auto pkey = key.toPropertyKey(arg1);
    RETURN_IF_EXCEPTION(scope, );
    object->putDirectMayBeIndex(arg1, pkey, value);
    RETURN_IF_EXCEPTION(scope, );
}

extern "C" [[ZIG_EXPORT(check_slow)]] void JSC__JSValue__putMayBeIndex(JSC::EncodedJSValue target, JSC::JSGlobalObject* globalObject, const BunString* key, JSC::EncodedJSValue value)
{
    auto& vm = JSC::getVM(globalObject);
    ThrowScope scope = DECLARE_THROW_SCOPE(vm);

    WTF::String keyStr = key->toWTFString(BunString::NonNull);
    JSC::Identifier identifier = JSC::Identifier::fromString(vm, keyStr);

    JSC::JSObject* object = JSC::JSValue::decode(target).asCell()->getObject();
    object->putDirectMayBeIndex(globalObject, JSC::PropertyName(identifier), JSC::JSValue::decode(value));
    RETURN_IF_EXCEPTION(scope, );
}

extern "C" bool JSC__JSValue__deleteProperty(JSC::EncodedJSValue target, JSC::JSGlobalObject* globalObject, const ZigString* key)
{
    JSC::JSValue targetValue = JSC::JSValue::decode(target);
    if (!targetValue.isObject())
        return false;

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::JSObject* object = targetValue.getObject();
    bool result = object->deleteProperty(globalObject, Zig::toIdentifier(*key, globalObject));
    RETURN_IF_EXCEPTION(scope, false);
    return result;
}

bool JSC__JSValue__isClass(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    JSValue value = JSValue::decode(JSValue0);
    auto callData = getCallData(value);

    switch (callData.type) {
    case CallData::Type::JS:
        return callData.js.functionExecutable->isClassConstructorFunction();
    case CallData::Type::Native:
        if (callData.native.isBoundFunction)
            return false;
        return value.isConstructor();
    default:
        return false;
    }
    return false;
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isCell(JSC::EncodedJSValue JSValue0) { return JSC::JSValue::decode(JSValue0).isCell(); }
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isCustomGetterSetter(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isCustomGetterSetter();
}
bool JSC__JSValue__isError(JSC::EncodedJSValue JSValue0)
{
    JSC::JSObject* obj = JSC::JSValue::decode(JSValue0).getObject();
    return obj != nullptr && obj->isErrorInstance();
}

bool JSC__JSValue__isAggregateError(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* global)
{
    JSValue value = JSC::JSValue::decode(JSValue0);
    if (value.isUndefinedOrNull() || !value || !value.isObject()) {
        return false;
    }

    if (JSC::ErrorInstance* err = dynamicDowncast<JSC::ErrorInstance>(value)) {
        return err->errorType() == JSC::ErrorType::AggregateError;
    }

    return false;
}

bool JSC__JSValue__isIterable(JSC::EncodedJSValue JSValue, JSC::JSGlobalObject* global)
{
    return JSC::hasIteratorMethod(global, JSC::JSValue::decode(JSValue));
}

void JSC__JSValue__forEach(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, void* ctx, void (*ArgFn3)(JSC::VM* arg0, JSC::JSGlobalObject* arg1, void* arg2, JSC::EncodedJSValue JSValue3))
{
    JSC::forEachInIterable(
        arg1, JSC::JSValue::decode(JSValue0),
        [ArgFn3, ctx](JSC::VM& vm, JSC::JSGlobalObject* global, JSC::JSValue value) -> void {
            ArgFn3(&vm, global, ctx, JSC::JSValue::encode(value));
        });
}

[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isCallable(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isCallable();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isGetterSetter(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isGetterSetter();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isHeapBigInt(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isHeapBigInt();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isInt32(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isInt32();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isInt32AsAnyInt(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isInt32AsAnyInt();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isNull(JSC::EncodedJSValue JSValue0) { return JSC::JSValue::decode(JSValue0).isNull(); }
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isNumber(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isNumber();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isObject(JSC::EncodedJSValue JSValue0)
{
    return JSValue0 != 0 && JSC::JSValue::decode(JSValue0).isObject();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isPrimitive(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isPrimitive();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isSymbol(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isSymbol();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isUInt32AsAnyInt(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isUInt32AsAnyInt();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isUndefined(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isUndefined();
}
[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isUndefinedOrNull(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).isUndefinedOrNull();
}

[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSValue__jsEmptyString(JSC::JSGlobalObject* arg0)
{
    return JSC::JSValue::encode(JSC::jsEmptyString(arg0->vm()));
}
[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSValue__jsNumberFromChar(unsigned char arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}
JSC::EncodedJSValue JSC__JSValue__jsNumberFromDouble(double arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}
JSC::EncodedJSValue JSC__JSValue__jsNumberFromInt32(int32_t arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}
JSC::EncodedJSValue JSC__JSValue__jsNumberFromInt64(int64_t arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}
[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSValue__jsNumberFromU16(uint16_t arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}
JSC::EncodedJSValue JSC__JSValue__jsNumberFromUint64(uint64_t arg0)
{
    return JSC::JSValue::encode(JSC::jsNumber(arg0));
}

[[ZIG_EXPORT(nothrow)]] int64_t JSC__JSValue__toInt64(JSC::EncodedJSValue val)
{
    JSC::JSValue value = JSC::JSValue::decode(val);
    ASSERT(value.isHeapBigInt() || value.isNumber());
    if (value.isHeapBigInt()) {
        if (auto* heapBigInt = value.asHeapBigInt()) {
            return heapBigInt->toBigInt64(heapBigInt);
        }
    }
    if (value.isInt32())
        return value.asInt32();
    return static_cast<int64_t>(value.asDouble());
}

uint8_t JSC__JSValue__asBigIntCompare(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue JSValue1)
{
    JSValue v1 = JSValue::decode(JSValue0);
    JSValue v2 = JSValue::decode(JSValue1);
    ASSERT(v1.isHeapBigInt());

#if USE(BIGINT32)
    if (v1.isBigInt32()) {
        int32_t v1Int = v1.bigInt32AsInt32();
        if (v2.isHeapBigInt()) {
            return static_cast<uint8_t>(JSBigInt::compare(v1Int, v2.asHeapBigInt()));
        } else if (v2.isBigInt32()) {
            return static_cast<uint8_t>(JSBigInt::compare(v1Int, v2.bigInt32AsInt32()));
        }

        double v2Double = v2.asNumber();
        if (v1Int == v2Double) {
            return static_cast<uint8_t>(JSBigInt::ComparisonResult::Equal);
        }
        if (v1Int < v2Double) {
            return static_cast<uint8_t>(JSBigInt::ComparisonResult::LessThan);
        }

        return static_cast<uint8_t>(JSBigInt::ComparisonResult::GreaterThan);
    }
#endif

    if (v1.isHeapBigInt()) {
        JSBigInt* v1BigInt = v1.asHeapBigInt();
        if (v2.isHeapBigInt()) {
            return static_cast<uint8_t>(JSBigInt::compare(v1BigInt, v2.asHeapBigInt()));
        }

#if USE(BIGINT32)
        if (v2.isBigInt32()) {
            return static_cast<uint8_t>(JSBigInt::compare(v1BigInt, v2.toInt32(globalObject)));
        }
#endif

        return static_cast<uint8_t>(JSBigInt::compareToDouble(v1BigInt, v2.asNumber()));
    }

    ASSERT_NOT_REACHED();
    return static_cast<uint8_t>(JSBigInt::ComparisonResult::Undefined);
}

JSC::EncodedJSValue JSC__JSValue__fromInt64NoTruncate(JSC::JSGlobalObject* globalObject, int64_t val)
{
    return JSC::JSValue::encode(JSC::JSBigInt::createFrom(globalObject, val));
}

JSC::EncodedJSValue JSC__JSValue__fromTimevalNoTruncate(JSC::JSGlobalObject* globalObject, int64_t nsec, int64_t sec)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    auto big_nsec = JSC::JSBigInt::createFrom(globalObject, nsec);
    RETURN_IF_EXCEPTION(scope, {});
    auto big_sec = JSC::JSBigInt::createFrom(globalObject, sec);
    RETURN_IF_EXCEPTION(scope, {});
    auto big_1e6 = JSC::JSBigInt::createFrom(globalObject, 1e6);
    RETURN_IF_EXCEPTION(scope, {});
    auto sec_as_nsec = JSC::JSBigInt::multiply(globalObject, big_1e6, big_sec);
    RETURN_IF_EXCEPTION(scope, {});
    ASSERT(sec_as_nsec.isHeapBigInt());
    auto* big_sec_as_nsec = sec_as_nsec.asHeapBigInt();
    ASSERT(big_sec_as_nsec);
    auto result = JSC::JSBigInt::add(globalObject, big_sec_as_nsec, big_nsec);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(result);
}

JSC::EncodedJSValue JSC__JSValue__bigIntSum(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue a, JSC::EncodedJSValue b)
{
    JSC::JSValue a_value = JSC::JSValue::decode(a);
    JSC::JSValue b_value = JSC::JSValue::decode(b);

    ASSERT(a_value.isHeapBigInt());
    auto* big_a = a_value.asHeapBigInt();
    ASSERT(big_a);

    ASSERT(b_value.isHeapBigInt());
    auto* big_b = b_value.asHeapBigInt();
    ASSERT(big_b);
    return JSC::JSValue::encode(JSC::JSBigInt::add(globalObject, big_a, big_b));
}

JSC::EncodedJSValue JSC__JSValue__fromUInt64NoTruncate(JSC::JSGlobalObject* globalObject, uint64_t val)
{
    return JSC::JSValue::encode(JSC::JSBigInt::createFrom(globalObject, val));
}

uint64_t JSC__JSValue__toUInt64NoTruncate(JSC::EncodedJSValue val)
{
    JSC::JSValue value = JSC::JSValue::decode(val);
    ASSERT(value.isHeapBigInt() || value.isNumber());

    if (value.isHeapBigInt()) {
        if (auto* heapBigInt = value.asHeapBigInt()) {
            return heapBigInt->toBigUInt64(heapBigInt);
        }
    }

    if (value.isInt32()) {
        return static_cast<uint64_t>(static_cast<int64_t>(value.asInt32()));
    }
    ASSERT(value.isDouble());

    // >= 2^64 (and +Infinity) saturates; below that JSC::toUInt64 is exact, NaN -> 0, negatives wrap like the int32 path.
    double number = value.asDouble();
    if (number >= 18446744073709551616.0)
        return std::numeric_limits<uint64_t>::max();
    return JSC::toUInt64(number);
}

JSC::EncodedJSValue JSC__JSValue__createObject2(JSC::JSGlobalObject* globalObject, const ZigString* arg1,
    const ZigString* arg2, JSC::EncodedJSValue JSValue3,
    JSC::EncodedJSValue JSValue4)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSObject* object = JSC::constructEmptyObject(globalObject);
    auto key1 = Zig::toIdentifier(*arg1, globalObject);
    JSC::PropertyDescriptor descriptor1;
    JSC::PropertyDescriptor descriptor2;

    descriptor1.setEnumerable(1);
    descriptor1.setConfigurable(1);
    descriptor1.setWritable(1);
    descriptor1.setValue(JSC::JSValue::decode(JSValue3));

    auto key2 = Zig::toIdentifier(*arg2, globalObject);

    descriptor2.setEnumerable(1);
    descriptor2.setConfigurable(1);
    descriptor2.setWritable(1);
    descriptor2.setValue(JSC::JSValue::decode(JSValue4));

    object->methodTable()
        ->defineOwnProperty(object, globalObject, key2, descriptor2, true);
    RETURN_IF_EXCEPTION(scope, {});
    object->methodTable()
        ->defineOwnProperty(object, globalObject, key1, descriptor1, true);
    RETURN_IF_EXCEPTION(scope, {});

    return JSC::JSValue::encode(object);
}

// Returns empty for exception, returns deleted if not found.
// Be careful when handling the return value.
// Cannot handle numeric index property names! If it is possible that this will be a integer index, use JSC__JSValue__getPropertyValue instead
[[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue JSC__JSValue__getIfPropertyExistsImpl(JSC::EncodedJSValue JSValue0,
    JSC::JSGlobalObject* globalObject,
    const unsigned char* arg1, size_t arg2)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    JSValue value = JSC::JSValue::decode(JSValue0);
    ASSERT_WITH_MESSAGE(!value.isEmpty(), "get() must not be called on empty value");

    auto& vm = JSC::getVM(globalObject);
    JSC::JSObject* object = value.getObject();
    if (!object) [[unlikely]] {
        return JSValue::encode(JSValue::decode(JSC::JSValue::ValueDeleted));
    }

    // Since Identifier might not ref the string, we need to ensure it doesn't get deref'd until this function returns
    const auto propertyString = String(StringImpl::createWithoutCopying({ byteCast<Latin1Character>(arg1), arg2 }));
    const auto identifier = JSC::Identifier::fromString(vm, propertyString);
    const auto property = JSC::PropertyName(identifier);

    return JSC::JSValue::encode(Bun::getIfPropertyExistsPrototypePollutionMitigationUnsafe(vm, globalObject, object, property));
}

// Returns empty for exception, returns deleted if not found.
// Be careful when handling the return value.
// Can handle numeric index property names safely. If you know that the property name is not an integer index, use JSC__JSValue__getIfPropertyExistsImpl instead.
JSC::EncodedJSValue JSC__JSValue__getPropertyValue(JSC::EncodedJSValue encodedValue,
    JSC::JSGlobalObject* globalObject,
    const unsigned char* propertyName, uint32_t propertyNameLength)
{

    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    JSValue value = JSC::JSValue::decode(encodedValue);
    ASSERT_WITH_MESSAGE(!value.isEmpty(), "getPropertyValue() must not be called on empty value");

    auto& vm = JSC::getVM(globalObject);
    JSC::JSObject* object = value.getObject();
    if (!object) [[unlikely]] {
        return JSValue::encode(JSValue::decode(JSC::JSValue::ValueDeleted));
    }

    // Since Identifier might not ref the string, we need to ensure it doesn't get deref'd until this function returns
    const auto propertyString = String(StringImpl::createWithoutCopying({ byteCast<Latin1Character>(propertyName), propertyNameLength }));
    const auto identifier = JSC::Identifier::fromString(vm, propertyString);
    const auto property = JSC::PropertyName(identifier);

    auto scope = DECLARE_THROW_SCOPE(vm);
    PropertySlot slot(object, PropertySlot::InternalMethodType::Get);
    if (!object->getPropertySlot(globalObject, property, slot)) {
        RETURN_IF_EXCEPTION(scope, {});
        return JSValue::encode(JSValue::decode(JSC::JSValue::ValueDeleted));
    }
    RETURN_IF_EXCEPTION(scope, {});

    JSValue result = slot.getValue(globalObject, property);
    RETURN_IF_EXCEPTION(scope, {});

    return JSValue::encode(result);
}

extern "C" JSC::EncodedJSValue JSC__JSValue__getOwn(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, BunString* propertyName)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);

    VM& vm = globalObject->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue value = JSC::JSValue::decode(JSValue0);
    WTF::String propertyNameString = propertyName->tag == BunStringTag::Empty ? WTF::emptyString() : propertyName->toWTFString(BunString::ZeroCopy);
    auto identifier = JSC::Identifier::fromString(vm, propertyNameString);
    auto property = JSC::PropertyName(identifier);
    PropertySlot slot(value, PropertySlot::InternalMethodType::GetOwnProperty);
    bool hasSlot = value.getOwnPropertySlot(globalObject, property, slot);
    RETURN_IF_EXCEPTION(scope, {});
    if (!hasSlot) return {};
    auto slotValue = slot.getValue(globalObject, property);
    RETURN_IF_EXCEPTION(scope, {});
    return JSValue::encode(slotValue);
}

JSC::EncodedJSValue JSC__JSValue__getIfPropertyExistsFromPath(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue arg1)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    VM& vm = globalObject->vm();
    ThrowScope scope = DECLARE_THROW_SCOPE(vm);
    JSValue value = JSValue::decode(JSValue0);
    JSValue path = JSValue::decode(arg1);

    if (path.isString()) {
        String pathString = path.toWTFString(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        uint32_t length = pathString.length();

        if (length == 0) {
            if (value.isUndefinedOrNull()) return {};
            auto* valueObject = value.toObject(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            JSValue prop = valueObject->getIfPropertyExists(globalObject, vm.propertyNames->emptyIdentifier);
            RETURN_IF_EXCEPTION(scope, {});
            return JSValue::encode(prop);
        }

        // Jest doesn't check for valid dot/bracket notation. It will skip all "[" and "]", and search for
        // an empty string for "." when it's the first or last character of the path, or if there are
        // two in a row.

        JSValue currProp = value;
        uint32_t i = 0;
        uint32_t j = 0;

        // if "." is the only character, it will search for an empty string twice.
        if (pathString.codeUnitAt(0) == '.') {
            if (currProp.isUndefinedOrNull()) return {};
            auto* currPropObject = currProp.toObject(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            currProp = currPropObject->getIfPropertyExists(globalObject, vm.propertyNames->emptyIdentifier);
            RETURN_IF_EXCEPTION(scope, {});
            if (currProp.isEmpty()) {
                return JSValue::encode(currProp);
            }
        }

        while (i < length) {
            char16_t ic = pathString.codeUnitAt(i);
            while (ic == '[' || ic == ']' || ic == '.') {
                i += 1;
                if (i == length) {

                    if (ic == '.') {
                        if (currProp.isUndefinedOrNull()) return {};
                        auto* currPropObject = currProp.toObject(globalObject);
                        RETURN_IF_EXCEPTION(scope, {});
                        currProp = currPropObject->getIfPropertyExists(globalObject, vm.propertyNames->emptyIdentifier);
                        RETURN_IF_EXCEPTION(scope, {});
                        return JSValue::encode(currProp);
                    }

                    // nothing found.
                    if (j == 0) {
                        return {};
                    }

                    return JSValue::encode(currProp);
                }

                char16_t previous = ic;
                ic = pathString.codeUnitAt(i);
                if (previous == '.' && ic == '.') {
                    if (currProp.isUndefinedOrNull()) return {};
                    auto* currPropObject = currProp.toObject(globalObject);
                    RETURN_IF_EXCEPTION(scope, {});
                    currProp = currPropObject->getIfPropertyExists(globalObject, vm.propertyNames->emptyIdentifier);
                    RETURN_IF_EXCEPTION(scope, {});
                    if (currProp.isEmpty()) {
                        return JSValue::encode(currProp);
                    }
                    continue;
                }
            }

            j = i;
            char16_t jc = pathString.codeUnitAt(j);
            while (!(jc == '[' || jc == ']' || jc == '.')) {
                j += 1;
                if (j == length) {
                    // break and search for property
                    break;
                }
                jc = pathString.codeUnitAt(j);
            }

            String propNameStr = pathString.substring(i, j - i);
            PropertyName propName = PropertyName(Identifier::fromString(vm, propNameStr));

            if (currProp.isUndefinedOrNull()) return {};
            auto* currPropObject = currProp.toObject(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            currProp = currPropObject->getIfPropertyExists(globalObject, propName);
            RETURN_IF_EXCEPTION(scope, {});
            if (currProp.isEmpty()) {
                return JSValue::encode(currProp);
            }

            i = j;
        }

        return JSValue::encode(currProp);
    }

    bool pathIsArray = isArray(globalObject, path);
    RETURN_IF_EXCEPTION(scope, {});
    if (pathIsArray) {
        // each item in array is property name, ignore dot/bracket notation
        JSValue currProp = value;
        auto* pathObject = path.toObject(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        forEachInArrayLike(globalObject, pathObject, [&](JSValue item) -> bool {
            if (!(item.isString() || item.isNumber())) {
                currProp = {};
                return false;
            }

            JSString* propNameString = item.toString(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            PropertyName propName = PropertyName(propNameString->toIdentifier(globalObject));
            RETURN_IF_EXCEPTION(scope, {});

            if (currProp.isUndefinedOrNull()) {
                currProp = {};
                return false;
            }
            auto* currPropObject = currProp.toObject(globalObject);
            RETURN_IF_EXCEPTION(scope, {});
            currProp = currPropObject->getIfPropertyExists(globalObject, propName);
            RETURN_IF_EXCEPTION(scope, {});
            if (currProp.isEmpty()) {
                return false;
            }

            return true;
        });
        RETURN_IF_EXCEPTION(scope, {});
        return JSValue::encode(currProp);
    }

    return {};
}

void JSC__JSValue__getSymbolDescription(JSC::EncodedJSValue symbolValue_, JSC::JSGlobalObject* arg1, ZigString* arg2)

{
    JSC::JSValue symbolValue = JSC::JSValue::decode(symbolValue_);

    if (!symbolValue.isSymbol())
        return;

    JSC::Symbol* symbol = JSC::asSymbol(symbolValue);

    auto& uid = symbol->uid();
    if (!uid.isNullSymbol() && !uid.isEmpty()) {
        *arg2 = Zig::toZigString(static_cast<WTF::StringImpl&>(uid));
    } else {
        *arg2 = ZigStringEmpty;
    }
}

JSC::EncodedJSValue JSC__JSValue__symbolFor(JSC::JSGlobalObject* globalObject, ZigString* arg2)
{

    auto& vm = JSC::getVM(globalObject);
    WTF::String string = Zig::toString(*arg2);
    return JSC::JSValue::encode(JSC::Symbol::create(vm, vm.symbolRegistry().symbolForKey(string)));
}

bool JSC__JSValue__symbolKeyFor(JSC::EncodedJSValue symbolValue_, JSC::JSGlobalObject* arg1, ZigString* arg2)
{
    JSC::JSValue symbolValue = JSC::JSValue::decode(symbolValue_);
    JSC::VM& vm = arg1->vm();

    if (!symbolValue.isSymbol())
        return false;

    JSC::PrivateName privateName = JSC::asSymbol(symbolValue)->privateName();
    SymbolImpl& uid = privateName.uid();
    if (!uid.symbolRegistry())
        return false;

    *arg2 = Zig::toZigString(JSC::jsString(vm, String { uid }), arg1);
    return true;
}

int32_t JSC__JSValue__toInt32(JSC::EncodedJSValue JSValue0)
{
    return JSC::JSValue::decode(JSValue0).asInt32();
}

CPP_DECL double Bun__JSValue__toNumber(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    ASSERT_NO_PENDING_EXCEPTION(arg1);
    auto scope = DECLARE_THROW_SCOPE(arg1->vm());
    double result = JSC::JSValue::decode(JSValue0).toNumber(arg1);
    RETURN_IF_EXCEPTION(scope, PNaN);
    return result;
}

CPP_DECL JSC::EncodedJSValue Bun__JSValue__toNumeric(JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue value)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    JSC::JSValue result = JSC::JSValue::decode(value).toNumeric(globalObject);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(result);
}

// truncates values larger than int32
[[ZIG_EXPORT(check_slow)]] int32_t JSC__JSValue__coerceToInt32(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    if (value.isCell() && value.isHeapBigInt()) {
        return static_cast<int32_t>(value.toBigInt64(arg1));
    }
    return value.toInt32(arg1);
}

[[ZIG_EXPORT(check_slow)]] int64_t JSC__JSValue__coerceToInt64(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    JSValue value = JSValue::decode(JSValue0);
    if (value.isCell() && value.isHeapBigInt()) {
        return value.toBigInt64(arg1);
    }

    if (value.isDouble()) {
        int64_t result = tryConvertToInt52(value.asDouble());
        if (result != JSValue::notInt52) {
            return result;
        }

        return static_cast<int64_t>(value.asDouble());
    }

    return value.toInt32(arg1);
}

[[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSValue__jsTDZValue()
{
    return JSC::JSValue::encode(JSC::jsTDZValue());
};

JSC::JSObject* JSC__JSValue__toObject(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    return value.toObject(arg1);
}

[[ZIG_EXPORT(null_is_throw)]] JSC::JSString* JSC__JSValue__toStringOrNull(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    return value.toStringOrNull(arg1);
}

[[ZIG_EXPORT(check_slow)]] bool JSC__JSValue__toMatch(JSC::EncodedJSValue regexValue, JSC::JSGlobalObject* global, JSC::EncodedJSValue value)
{
    ASSERT_NO_PENDING_EXCEPTION(global);
    JSC::JSValue regex = JSC::JSValue::decode(regexValue);
    JSC::JSValue str = JSC::JSValue::decode(value);
    if (regex.asCell()->type() != RegExpObjectType || !str.isString()) {
        return false;
    }
    JSC::RegExpObject* regexObject = dynamicDowncast<JSC::RegExpObject>(regex);

    return !!regexObject->match(global, JSC::asString(str));
}

bool JSC__JSValue__stringIncludes(JSC::EncodedJSValue value, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue other)
{
    VM& vm = globalObject->vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    WTF::String stringToSearchIn = JSC::JSValue::decode(value).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    WTF::String searchString = JSC::JSValue::decode(other).toWTFString(globalObject);
    RETURN_IF_EXCEPTION(scope, {});

    return stringToSearchIn.find(searchString, 0) != WTF::notFound;
}

extern "C" JSC::EncodedJSValue JSC__Exception__asJSValue(JSC::Exception* exception)
{
    return JSC::JSValue::encode(exception);
}

extern "C" JSC::EncodedJSValue JSC__Exception__getValue(JSC::Exception* exception)
{
    return JSC::JSValue::encode(exception->value());
}

void JSC__VM__releaseWeakRefs(JSC::VM* arg0)
{
    arg0->finalizeSynchronousJSExecution();
}

void JSC__JSValue__getClassName(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, ZigString* arg2)
{
    JSValue value = JSValue::decode(JSValue0);
    JSC::JSCell* cell = value.asCell();
    if (cell == nullptr || !cell->isObject()) {
        arg2->len = 0;
        return;
    }

    const char* ptr = cell->className();
    auto view = WTF::StringView(std::span { ptr, strlen(ptr) });

    // Fallback to .name if className is empty
    if (view.length() == 0 || StringView("Function"_s) == view) {
        JSC__JSValue__getNameProperty(JSValue0, arg1, arg2);
        return;
    }

    JSObject* obj = value.toObject(arg1);

    auto calculated = JSObject::calculatedClassName(obj);
    if (calculated.length() > 0) {
        *arg2 = Zig::toZigString(calculated);
        return;
    }

    *arg2 = Zig::toZigString(view);
}

bool JSC__JSValue__getClassInfoName(JSValue value, const uint8_t** outPtr, size_t* outLen)
{
    if (auto info = value.classInfoOrNull()) {
        *outPtr = byteCast<uint8_t>(info->className.span8().data());
        *outLen = info->className.span8().size();
        return true;
    }
    return false;
}

void JSC__JSValue__getNameProperty(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* arg1, ZigString* arg2)
{
    JSC::JSObject* obj = JSC::JSValue::decode(JSValue0).getObject();
    JSC::VM& vm = arg1->vm();
    auto scope = DECLARE_THROW_SCOPE(vm);

    if (obj == nullptr) {
        arg2->len = 0;
        return;
    }

    JSC::JSValue name = obj->getIfPropertyExists(arg1, vm.propertyNames->toStringTagSymbol);
    RETURN_IF_EXCEPTION(scope, );

    if (name && name.isString()) {
        auto str = name.toWTFString(arg1);
        if (!str.isEmpty()) {
            *arg2 = Zig::toZigString(str);
            return;
        }
    }

    if (JSC::JSFunction* function = dynamicDowncast<JSC::JSFunction>(obj)) {

        WTF::String actualName = function->name(vm);
        if (!actualName.isEmpty() || function->isHostOrBuiltinFunction()) {
            *arg2 = Zig::toZigString(actualName);
            return;
        }

        actualName = function->jsExecutable()->name().string();

        *arg2 = Zig::toZigString(actualName);
        return;
    }

    if (JSC::InternalFunction* function = dynamicDowncast<JSC::InternalFunction>(obj)) {
        *arg2 = Zig::toZigString(function->name());
        return;
    }

    arg2->len = 0;
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSValue__getName(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, BunString* arg2)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    if (!value.isObject()) {
        *arg2 = BunStringEmpty;
        return;
    }
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    JSObject* object = value.getObject();
    auto displayName = JSC::getCalculatedDisplayName(vm, object);

    // JSC doesn't include @@toStringTag in calculated display name
    if (displayName.isEmpty()) {
        auto toStringTagValue = object->getIfPropertyExists(globalObject, vm.propertyNames->toStringTagSymbol);
        RETURN_IF_EXCEPTION(scope, );
        if (toStringTagValue) {
            if (toStringTagValue.isString()) {
                displayName = toStringTagValue.toWTFString(globalObject);
            }
        }
    }

    *arg2 = Bun::toStringRef(displayName);
}

JSC::EncodedJSValue JSC__JSValue__toError_(JSC::EncodedJSValue JSValue0)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    if (value.isEmpty() || !value.isCell())
        return {};

    JSC::JSCell* cell = value.asCell();

    switch (cell->type()) {
    case JSC::ErrorInstanceType:
        return JSC::JSValue::encode(value);

    case JSC::CellType:
        if (cell->inherits<JSC::Exception>()) {
            JSC::Exception* exception = uncheckedDowncast<JSC::Exception>(cell);
            return JSC::JSValue::encode(exception->value());
        }
    default: {
    }
    }

    return {};
}

#pragma mark - JSC::VM

size_t JSC__VM__runGC(JSC::VM* vm, bool sync)
{
    JSC::JSLockHolder lock(vm);

#if IS_MALLOC_DEBUGGING_ENABLED && OS(DARWIN)
    if (!malloc_zone_check(nullptr)) {
        BUN_PANIC("Heap corruption detected!!");
    }
#endif

    vm->finalizeSynchronousJSExecution();

    vm->sourceProviderCacheMap.clear();
    if (sync) {
        vm->heap.deleteAllUnlinkedCodeBlocks(JSC::PreventCollectionAndDeleteAllCode);
        vm->heap.collectNow(JSC::Sync, JSC::CollectionScope::Full);
#if IS_MALLOC_DEBUGGING_ENABLED && OS(DARWIN)
        malloc_zone_pressure_relief(nullptr, 0);
#endif
    } else {
        vm->heap.deleteAllUnlinkedCodeBlocks(JSC::DeleteAllCodeIfNotCollecting);
        vm->heap.collectSync(JSC::CollectionScope::Full);
    }

    vm->finalizeSynchronousJSExecution();

#if IS_MALLOC_DEBUGGING_ENABLED && OS(DARWIN)
    if (!malloc_zone_check(nullptr)) {
        BUN_PANIC("Heap corruption detected after GC!!");
    }
#endif

    return vm->heap.sizeAfterLastFullCollection();
}

[[ZIG_EXPORT(nothrow)]] bool JSC__VM__isJITEnabled()
{
    return JSC::Options::useJIT();
}

void JSC__VM__clearExecutionTimeLimit(JSC::VM* vm)
{
    JSC::JSLockHolder locker(vm);
    if (vm->watchdog())
        vm->watchdog()->setTimeLimit(JSC::Watchdog::noTimeLimit);
}
void JSC__VM__setExecutionTimeLimit(JSC::VM* vm, double limit)
{
    JSC::JSLockHolder locker(vm);
    JSC::Watchdog& watchdog = vm->ensureWatchdog();
    watchdog.setTimeLimit(WTF::Seconds { limit });
}

bool JSC__JSValue__isTerminationException(JSC::EncodedJSValue JSValue0)
{
    JSC::Exception* exception = dynamicDowncast<JSC::Exception>(JSC::JSValue::decode(JSValue0));
    if (exception == nullptr)
        return false;

    return exception->vm().isTerminationException(exception);
}

void JSC__VM__shrinkFootprint(JSC::VM* arg0)
{
    arg0->shrinkFootprintWhenIdle();
};

void JSC__VM__holdAPILock(JSC::VM* arg0, void* ctx, void (*callback)(void* arg0))
{
    JSC::JSLockHolder locker(arg0);
    callback(ctx);
}

// The following two functions are copied 1:1 from JSLockHolder to provide a
// new, more ergonomic binding for interacting with the lock from Zig
// https://github.com/WebKit/WebKit/blob/main/Source/JavaScriptCore/runtime/JSLock.cpp

extern "C" void JSC__VM__getAPILock(JSC::VM* vm)
{
    // https://github.com/WebKit/WebKit/blob/6cb5017d237ef7cb898582a22f05acca22322845/Source/JavaScriptCore/runtime/JSLock.cpp#L67
    vm->apiLock().lock();
}

extern "C" void JSC__VM__releaseAPILock(JSC::VM* vm)
{
    // https://github.com/WebKit/WebKit/blob/6cb5017d237ef7cb898582a22f05acca22322845/Source/JavaScriptCore/runtime/JSLock.cpp#L72
    RefPtr<JSLock> apiLock(&vm->apiLock());
    apiLock->unlock();
}

void JSC__JSString__iterator(JSC::JSString* arg0, JSC::JSGlobalObject* arg1, void* arg2)
{
    jsstring_iterator* iter = (jsstring_iterator*)arg2;
    arg0->value(iter);
}

void JSC__VM__deleteAllCode(JSC::VM* arg1, JSC::JSGlobalObject* globalObject)
{
    JSC::JSLockHolder locker(globalObject->vm());

    arg1->drainMicrotasks();
    globalObject->moduleLoader()->clearAll();
    arg1->deleteAllCode(JSC::DeleteAllCodeEffort::PreventCollectionAndDeleteAllCode);
    arg1->heap.reportAbandonedObjectGraph();
}

void JSC__VM__reportExtraMemory(JSC::VM* arg0, size_t arg1)
{
    arg0->heap.deprecatedReportExtraMemory(arg1);
}

void JSC__VM__deinit(JSC::VM* arg1, JSC::JSGlobalObject* globalObject)
{
}

void JSC__VM__drainMicrotasks(JSC::VM* arg0)
{
    arg0->drainMicrotasks();
}

bool JSC__VM__executionForbidden(JSC::VM* arg0)
{
    return (*arg0).executionForbidden();
}

bool JSC__VM__isEntered(JSC::VM* arg0)
{
    return (*arg0).isEntered();
}

[[ZIG_EXPORT(nothrow)]]
bool JSC__VM__isTerminationException(JSC::VM* vm, JSC::Exception* exception)
{
    return vm->isTerminationException(exception);
}

[[ZIG_EXPORT(nothrow)]]
void JSC__VM__clearHasTerminationRequest(JSC::VM* vm)
{
    vm->clearHasTerminationRequest();
}
[[ZIG_EXPORT(nothrow)]]
bool JSC__VM__hasTerminationRequest(JSC::VM* vm)
{
    return vm->hasTerminationRequest();
}

void JSC__VM__setExecutionForbidden(JSC::VM* arg0, bool arg1)
{
    (*arg0).setExecutionForbidden();
}

// These may be called concurrently from another thread.
void JSC__VM__notifyNeedTermination(JSC::VM* arg0)
{
    JSC::VM& vm = *arg0;
    bool didEnter = vm.currentThreadIsHoldingAPILock();
    if (didEnter)
        vm.apiLock().unlock();
    vm.setHasTerminationRequest();
    vm.notifyNeedTermination();
    if (didEnter)
        vm.apiLock().lock();
}
void JSC__VM__notifyNeedDebuggerBreak(JSC::VM* arg0)
{
    (*arg0).notifyNeedDebuggerBreak();
}
void JSC__VM__notifyNeedShellTimeoutCheck(JSC::VM* arg0)
{
    (*arg0).notifyNeedShellTimeoutCheck();
}
void JSC__VM__notifyNeedWatchdogCheck(JSC::VM* arg0)
{
    (*arg0).notifyNeedWatchdogCheck();
}

void JSC__VM__throwError(JSC::VM* vm_, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue encodedValue)
{
    JSC::VM& vm = *reinterpret_cast<JSC::VM*>(vm_);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSValue value = JSValue::decode(encodedValue);
    scope.assertNoException(); // can't throw an exception when there's already one.
    ASSERT(!value.isEmpty()); // can't throw an empty value.

    // This case can happen if we did not call .toError() on a JSValue.
    if (value.isCell()) {
        JSC::JSCell* cell = value.asCell();
        if (cell->type() == JSC::CellType && cell->inherits<JSC::Exception>()) {
            scope.throwException(arg1, uncheckedDowncast<JSC::Exception>(value));
            return;
        }
    }

    // Do not call .getObject() on it.
    // https://github.com/oven-sh/bun/issues/13311
    JSC::Exception* exception = JSC::Exception::create(vm, value);
    scope.throwException(arg1, exception);
}

/// **DEPRECATED** This function does not notify the VM about the rejection,
/// meaning it will not trigger unhandled rejection handling. Use JSC__JSPromise__rejectedPromise instead.
JSC::EncodedJSValue JSC__JSPromise__rejectedPromiseValue(JSC::JSGlobalObject* globalObject,
    JSC::EncodedJSValue JSValue1)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSPromise* promise = JSC::JSPromise::create(vm, globalObject->promiseStructure());
    promise->setFlags(static_cast<uint16_t>(JSC::JSPromise::Status::Rejected));
    promise->setSlot(vm, JSC::JSValue::decode(JSValue1));
    JSC::ensureStillAliveHere(promise);
    JSC::ensureStillAliveHere(JSC::JSValue::decode(JSValue1));
    return JSC::JSValue::encode(promise);
}

JSC::EncodedJSValue JSC__JSPromise__resolvedPromiseValue(JSC::JSGlobalObject* globalObject,
    JSC::EncodedJSValue JSValue1)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::JSPromise* promise = JSC::JSPromise::create(vm, globalObject->promiseStructure());
    promise->setFlags(static_cast<uint16_t>(JSC::JSPromise::Status::Fulfilled));
    promise->setSlot(vm, JSC::JSValue::decode(JSValue1));
    JSC::ensureStillAliveHere(promise);
    JSC::ensureStillAliveHere(JSC::JSValue::decode(JSValue1));
    return JSC::JSValue::encode(promise);
}
}

JSC::EncodedJSValue JSC__JSValue__createUninitializedUint8Array(JSC::JSGlobalObject* arg0, size_t arg1)
{
    JSC::JSValue value = JSC::JSUint8Array::createUninitialized(arg0, arg0->m_typedArrayUint8.get(arg0), arg1);
    return JSC::JSValue::encode(value);
}

// This enum must match the zig enum in src/jsc/bindings/JSValue.zig JSValue.BuiltinName
enum class BuiltinNamesMap : uint8_t {
    method,
    headers,
    status,
    statusText,
    url,
    body,
    data,
    toString,
    redirect,
    inspectCustom,
    highWaterMark,
    path,
    stream,
    asyncIterator,
    name,
    message,
    error,
    defaultKeyword,
    encoding,
    fatal,
    ignoreBOM,
    type,
    signal,
    cmd,
    errors,
};

static inline const JSC::Identifier& builtinNameMap(JSC::VM& vm, unsigned char name)
{

    auto clientData = WebCore::clientData(vm);
    switch (static_cast<BuiltinNamesMap>(name)) {
    case BuiltinNamesMap::method: {
        return clientData->builtinNames().methodPublicName();
    }
    case BuiltinNamesMap::headers: {
        return clientData->builtinNames().headersPublicName();
    }
    case BuiltinNamesMap::statusText: {
        return clientData->builtinNames().statusTextPublicName();
    }
    case BuiltinNamesMap::status: {
        return clientData->builtinNames().statusPublicName();
    }
    case BuiltinNamesMap::url: {
        return clientData->builtinNames().urlPublicName();
    }
    case BuiltinNamesMap::body: {
        return clientData->builtinNames().bodyPublicName();
    }
    case BuiltinNamesMap::data: {
        return clientData->builtinNames().dataPublicName();
    }
    case BuiltinNamesMap::toString: {
        return vm.propertyNames->toString;
    }
    case BuiltinNamesMap::redirect: {
        return clientData->builtinNames().redirectPublicName();
    }
    case BuiltinNamesMap::inspectCustom: {
        return clientData->builtinNames().inspectCustomPublicName();
    }
    case BuiltinNamesMap::highWaterMark: {
        return clientData->builtinNames().highWaterMarkPublicName();
    }
    case BuiltinNamesMap::path: {
        return clientData->builtinNames().pathPublicName();
    }
    case BuiltinNamesMap::stream: {
        return clientData->builtinNames().streamPublicName();
    }
    case BuiltinNamesMap::asyncIterator: {
        return vm.propertyNames->asyncIteratorSymbol;
    }
    case BuiltinNamesMap::name: {
        return vm.propertyNames->name;
    }
    case BuiltinNamesMap::message: {
        return vm.propertyNames->message;
    }
    case BuiltinNamesMap::error: {
        return vm.propertyNames->error;
    }
    case BuiltinNamesMap::defaultKeyword: {
        return vm.propertyNames->defaultKeyword;
    }
    case BuiltinNamesMap::encoding: {
        return clientData->builtinNames().encodingPublicName();
    }
    case BuiltinNamesMap::fatal: {
        return clientData->builtinNames().fatalPublicName();
    }
    case BuiltinNamesMap::ignoreBOM: {
        return clientData->builtinNames().ignoreBOMPublicName();
    }
    case BuiltinNamesMap::type: {
        return vm.propertyNames->type;
    }
    case BuiltinNamesMap::signal: {
        return clientData->builtinNames().signalPublicName();
    }
    case BuiltinNamesMap::cmd: {
        return clientData->builtinNames().cmdPublicName();
    }
    case BuiltinNamesMap::errors: {
        return vm.propertyNames->errors;
    }
    default: {
        ASSERT_NOT_REACHED();
        __builtin_unreachable();
    }
    }
}

JSC::EncodedJSValue JSC__JSValue__fastGetDirect_(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, unsigned char arg2)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    ASSERT(value.isCell());
    return JSValue::encode(value.getObject()->getDirect(globalObject->vm(), PropertyName(builtinNameMap(globalObject->vm(), arg2))));
}

// Returns empty for exception, returns deleted if not found.
// Be careful when handling the return value.
JSC::EncodedJSValue JSC__JSValue__fastGet(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, unsigned char arg2)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    ASSERT(value.isCell());

    JSC::JSObject* object = value.getObject();
    ASSERT_WITH_MESSAGE(object, "fastGet() called on non-object. Check that the JSValue is an object before calling fastGet().");
    auto& vm = JSC::getVM(globalObject);

    const auto property = JSC::PropertyName(builtinNameMap(vm, arg2));
    return JSC::JSValue::encode(Bun::getIfPropertyExistsPrototypePollutionMitigationUnsafe(vm, globalObject, object, property));
}

extern "C" JSC::EncodedJSValue JSC__JSValue__fastGetOwn(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, unsigned char arg2)
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    ASSERT(value.isCell());
    PropertySlot slot = PropertySlot(value, PropertySlot::InternalMethodType::GetOwnProperty);
    const Identifier name = builtinNameMap(globalObject->vm(), arg2);
    auto* object = value.getObject();

    if (object->getOwnPropertySlot(object, globalObject, name, slot)) {
        return JSValue::encode(slot.getValue(globalObject, name));
    }

    return {};
}

bool JSC__JSValue__toBoolean(JSC::EncodedJSValue JSValue0)
{
    // We count masquerades as undefined as true.
    return JSValue::decode(JSValue0).pureToBoolean() != TriState::False;
}

extern "C" void JSGlobalObject__throwStackOverflow(JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    throwStackOverflowError(globalObject, scope);
}

static bool endsPrototypeWalk(JSC::JSGlobalObject* globalObject, JSC::JSObject* prototype)
{
    auto* realm = prototype->realmMayBeNull();
    return (realm && (prototype == realm->objectPrototype() || prototype == realm->functionPrototype()))
        || (prototype->inherits<JSGlobalProxy>() && uncheckedDowncast<JSGlobalProxy>(prototype)->target() != globalObject);
}

template<bool nonIndexedOnly>
static void JSC__JSValue__forEachPropertyImpl(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, void* arg2, void (*iter)(JSC::JSGlobalObject* arg0, void* ctx, ZigString* arg2, JSC::EncodedJSValue JSValue3, bool isSymbol, bool isPrivateSymbol), bool callOwnGetters)
{
    ASSERT_NO_PENDING_EXCEPTION(globalObject);
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    JSC::JSObject* object = value.getObject();
    if (!object)
        return;

    auto& vm = JSC::getVM(globalObject);

    if (!vm.isSafeToRecurse()) [[unlikely]] {
        auto throwScopeForStackOverflowException = DECLARE_THROW_SCOPE(vm);
        throwStackOverflowError(globalObject, throwScopeForStackOverflowException);
        return;
    }

    size_t prototypeCount = 0;
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    JSC::Structure* structure = object->structure();
    bool fast = !nonIndexedOnly && canPerformFastPropertyEnumerationForIterationBun(structure);
    JSValue prototypeObject = value;

    if (fast) {
        if (structure->outOfLineSize() == 0 && structure->inlineSize() == 0) {
            fast = false;

            JSValue proto = object->getPrototype(globalObject);
            RETURN_IF_EXCEPTION(scope, );
            if (proto) {
                if ((structure = proto.structureOrNull())) {
                    prototypeObject = proto;
                    fast = canPerformFastPropertyEnumerationForIterationBun(structure);
                    prototypeCount = 1;
                }
            }
        }
    }
    auto* propertyNames = vm.propertyNames;
    auto& builtinNames = WebCore::builtinNames(vm);
    constexpr size_t inlineThreshold = 16;
    struct VisitedProperties {
        WTF::Vector<UniquedStringImpl*, 16> inlineList;
        WTF::HashSet<UniquedStringImpl*> set;

        bool add(UniquedStringImpl* uid)
        {
            if (set.isEmpty()) {
                if (inlineList.contains(uid))
                    return false;
                if (inlineList.size() < inlineThreshold) {
                    inlineList.append(uid);
                    return true;
                }
                for (auto* existing : inlineList)
                    set.add(existing);
                inlineList.clear();
            }
            return set.add(uid).isNewEntry;
        }
    };
    VisitedProperties visitedProperties;

restart:
    if (fast) {
        bool anyHits = false;
        JSC::JSObject* objectToUse = prototypeObject.getObject();
        struct MaterializedProperty {
            Identifier id;
            UniquedStringImpl* prop;
            PropertyOffset offset;
            unsigned attributes;
        };
        WTF::Vector<MaterializedProperty, 16> materializedProperties;
        structure->forEachProperty(vm, [&](const PropertyTableEntry& entry) -> bool {
            if ((entry.attributes() & (PropertyAttribute::Function)) == 0 && (entry.attributes() & (PropertyAttribute::Builtin)) != 0) {
                return true;
            }
            auto* prop = entry.key();

            if (prop == propertyNames->constructor
                || prop == propertyNames->underscoreProto
                || prop == propertyNames->toStringTagSymbol || (objectToUse != object && prop == propertyNames->__esModule))
                return true;

            if (builtinNames.bunNativePtrPrivateName() == prop)
                return true;

            if (objectToUse == object && (entry.attributes() & PropertyAttribute::DontEnum))
                return true;

            if (!visitedProperties.add(prop)) {
                return true;
            }

            materializedProperties.append({ Identifier::fromUid(vm, prop), prop, entry.offset(), entry.attributes() });
            return true;
        });

        for (auto& entry : materializedProperties) {
            auto* prop = entry.prop;
            bool isPrivate = prop->isSymbol() && entry.id.isPrivateName();

            if (isPrivate && !JSC::Options::showPrivateScriptsInStackTraces())
                continue;

            JSC::JSValue propertyValue = JSValue();

            if (objectToUse == object && objectToUse->structure() == structure) {
                propertyValue = objectToUse->getDirect(entry.offset);
                if (!propertyValue) {
                    (void)scope.tryClearException();
                    continue;
                }
            }

            if (!propertyValue || (propertyValue.isGetterSetter() && !((entry.attributes & PropertyAttribute::Accessor) != 0))) {
                propertyValue = objectToUse->getIfPropertyExists(globalObject, entry.id);
            }

            // Ignore exceptions due to getters.
            CLEAR_IF_EXCEPTION(scope);

            if (!propertyValue)
                continue;

            if (callOwnGetters) {
                if (objectToUse == object && propertyValue.isGetterSetter()) {
                    JSC::JSValue accessor = propertyValue;
                    propertyValue = uncheckedDowncast<GetterSetter>(accessor)->callGetter(globalObject, object);
                    if (scope.exception()) [[unlikely]] {
                        if (!scope.tryClearException())
                            return;
                        propertyValue = accessor;
                    }
                }
            }

            anyHits = true;
            JSC::EnsureStillAliveScope ensureStillAliveScope(propertyValue);
            ZigString key = toZigString(prop);

            iter(globalObject, arg2, &key, JSC::JSValue::encode(propertyValue), prop->isSymbol(), isPrivate);
            // Propagate exceptions from callbacks.
            RETURN_IF_EXCEPTION(scope, );
        }

        if (anyHits) {
            if (prototypeCount++ < 5) {
                JSValue proto = prototypeObject.getPrototype(globalObject);
                RETURN_IF_EXCEPTION(scope, );
                if (auto* protoObject = proto.getObject(); protoObject && !endsPrototypeWalk(globalObject, protoObject)) {
                    if ((structure = protoObject->structure())) {
                        prototypeObject = proto;
                        fast = canPerformFastPropertyEnumerationForIterationBun(structure);
                        goto restart;
                    }
                }
            }
            return;
        }
    }

    JSC::PropertyNameArrayBuilder properties(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);

    {

        JSObject* iterating = prototypeObject.getObject();
        // The global of another realm shows what the program put on it, not the realm's builtins.
        auto* globalProxy = dynamicDowncast<JSGlobalProxy>(object);
        const bool isOtherGlobal = globalProxy && globalProxy->target() != globalObject;

        while (iterating && (iterating == object || !endsPrototypeWalk(globalObject, iterating)) && prototypeCount++ < 5) {
            if constexpr (nonIndexedOnly) {
                iterating->getOwnNonIndexPropertyNames(globalObject, properties, DontEnumPropertiesMode::Include);
            } else {
                iterating->methodTable()->getOwnPropertyNames(iterating, globalObject, properties, isOtherGlobal ? DontEnumPropertiesMode::Exclude : DontEnumPropertiesMode::Include);
            }

            RETURN_IF_EXCEPTION(scope, void());
            for (auto& property : properties) {
                if (property.isNull()) [[unlikely]]
                    continue;

                // ignore constructor
                if (property == propertyNames->constructor || builtinNames.bunNativePtrPrivateName() == property)
                    continue;

                if constexpr (nonIndexedOnly) {
                    if (property == propertyNames->length) {
                        continue;
                    }
                }

                JSC::PropertySlot slot(object, PropertySlot::InternalMethodType::Get);
                bool hasProperty = object->getPropertySlot(globalObject, property, slot);
                // Ignore exceptions from "Get" proxy traps and lazy initializers; they also report the property as not found.
                if (scope.exception()) [[unlikely]] {
                    (void)scope.tryClearException();
                    continue;
                }
                if (!hasProperty)
                    continue;

                if ((slot.attributes() & PropertyAttribute::DontEnum) != 0) {
                    if (property == propertyNames->underscoreProto
                        || property == propertyNames->toStringTagSymbol || property == propertyNames->__esModule)
                        continue;
                }

                if (!visitedProperties.add(static_cast<UniquedStringImpl*>(property.impl())))
                    continue;

                if (iterating == object && (slot.attributes() & PropertyAttribute::DontEnum))
                    continue;

                ZigString key = toZigString(property.isSymbol() && !property.isPrivateName() ? property.impl() : property.string());

                JSC::JSValue propertyValue = jsUndefined();

                if ((slot.attributes() & PropertyAttribute::DontEnum) != 0) {
                    if ((slot.attributes() & PropertyAttribute::Accessor) != 0) {
                        // If we can't use getPureResult, let's at least say it was a [Getter]
                        if (!slot.isCacheableGetter()) {
                            propertyValue = slot.getterSetter();
                        } else {
                            propertyValue = slot.getPureResult();
                        }
                    } else if (slot.attributes() & PropertyAttribute::BuiltinOrFunction) {
                        propertyValue = slot.getValue(globalObject, property);
                    } else if (slot.isCustom()) {
                        propertyValue = slot.getValue(globalObject, property);
                    } else if (slot.isValue()) {
                        propertyValue = slot.getValue(globalObject, property);
                    } else if (object->getOwnPropertySlot(object, globalObject, property, slot)) {
                        propertyValue = slot.getValue(globalObject, property);
                    }
                } else if (callOwnGetters && iterating == object && slot.isAccessor()) {
                    propertyValue = slot.getValue(globalObject, property);
                    if (scope.exception()) [[unlikely]] {
                        if (!scope.tryClearException())
                            return;
                        propertyValue = slot.getterSetter();
                    }
                } else if (slot.isAccessor()) {
                    // If we can't use getPureResult, let's at least say it was a [Getter]
                    if (!slot.isCacheableGetter()) {
                        propertyValue = slot.getterSetter();
                    } else {
                        propertyValue = slot.getPureResult();
                    }
                } else {
                    propertyValue = slot.getValue(globalObject, property);
                }

                // Ignore exceptions from getters / lazy initializers and skip the property.
                if (scope.exception()) [[unlikely]] {
                    (void)scope.tryClearException();
                    continue;
                }
                if (!propertyValue)
                    continue;

                JSC::EnsureStillAliveScope ensureStillAliveScope(propertyValue);

                bool isPrivate = property.isPrivateName();

                if (isPrivate && !JSC::Options::showPrivateScriptsInStackTraces())
                    continue;

                iter(globalObject, arg2, &key, JSC::JSValue::encode(propertyValue), property.isSymbol(), isPrivate);

                // Propagate exceptions from callbacks.
                RETURN_IF_EXCEPTION(scope, void());
            }
            if constexpr (nonIndexedOnly) {
                break;
            }

            // reuse memory
            properties.data()->propertyNameVector().shrink(0);
            if (iterating->isCallable())
                break;
            if (iterating == globalObject || isOtherGlobal)
                break;
            JSValue prototype = iterating->getPrototype(globalObject);
            if (scope.exception()) [[unlikely]] {
                properties.releaseData();
                RETURN_IF_EXCEPTION(scope, void());
            }
            if (!prototype)
                break;
            iterating = prototype.getObject();
        }
    }

    properties.releaseData();
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSValue__forEachProperty(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, void* arg2, void (*iter)([[ZIG_NONNULL]] JSC::JSGlobalObject* arg0, void* ctx, [[ZIG_NONNULL]] ZigString* arg2, JSC::EncodedJSValue JSValue3, bool isSymbol, bool isPrivateSymbol))
{
    JSC__JSValue__forEachPropertyImpl<false>(JSValue0, globalObject, arg2, iter, false);
}

extern "C" void JSC__JSValue__forEachPropertyNonIndexed(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, void* arg2, void (*iter)(JSC::JSGlobalObject* arg0, void* ctx, ZigString* arg2, JSC::EncodedJSValue JSValue3, bool isSymbol, bool isPrivateSymbol))
{
    JSC__JSValue__forEachPropertyImpl<true>(JSValue0, globalObject, arg2, iter, false);
}

extern "C" void JSC__JSValue__forEachOwnIndexedProperty(
    JSC::EncodedJSValue JSValue0,
    JSC::JSGlobalObject* globalObject,
    void* ctx,
    bool (*iter)(JSC::JSGlobalObject* globalObject, void* ctx, uint32_t index, JSC::EncodedJSValue value))
{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    JSC::JSObject* object = value.getObject();
    if (!object)
        return;

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::PropertyNameArrayBuilder properties(vm, PropertyNameMode::Strings, PrivateSymbolMode::Exclude);
    JSC::JSObject::getOwnPropertyNames(object, globalObject, properties, DontEnumPropertiesMode::Include);
    RETURN_IF_EXCEPTION(scope, void());

    size_t count = 0;
    for (auto& property : properties) {
        if (property.isNull()) [[unlikely]]
            continue;
        auto index = JSC::parseIndex(property);
        if (!index.has_value())
            continue;
        uint32_t idx = index.value();
        JSC::JSValue elem = object->getDirectIndex(globalObject, idx);
        if (!elem)
            continue;
        if (!iter(globalObject, ctx, idx, JSC::JSValue::encode(elem)))
            break;
        if (++count >= 101)
            break;
    }
}

extern "C" [[ZIG_EXPORT(nothrow)]] bool JSC__isBigIntInUInt64Range(JSC::EncodedJSValue value, uint64_t max, uint64_t min)
{
    JSValue jsValue = JSValue::decode(value);
    if (!jsValue.isHeapBigInt())
        return false;

    JSC::JSBigInt* bigInt = jsValue.asHeapBigInt();
    auto result = bigInt->compare(bigInt, min);
    if (result == JSBigInt::ComparisonResult::GreaterThan || result == JSBigInt::ComparisonResult::Equal) {
        return true;
    }
    result = bigInt->compare(bigInt, max);
    return result == JSBigInt::ComparisonResult::LessThan || result == JSBigInt::ComparisonResult::Equal;
}

extern "C" [[ZIG_EXPORT(nothrow)]] bool JSC__isBigIntInInt64Range(JSC::EncodedJSValue value, int64_t min, int64_t max)
{
    JSValue jsValue = JSValue::decode(value);
    if (!jsValue.isHeapBigInt())
        return false;

    JSC::JSBigInt* bigInt = jsValue.asHeapBigInt();
    auto minResult = bigInt->compare(bigInt, min);
    if (minResult == JSBigInt::ComparisonResult::LessThan) {
        return false;
    }
    auto maxResult = bigInt->compare(bigInt, max);
    return maxResult == JSBigInt::ComparisonResult::LessThan || maxResult == JSBigInt::ComparisonResult::Equal;
}

[[ZIG_EXPORT(check_slow)]] void JSC__JSValue__forEachPropertyOrdered(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, void* arg2, void (*iter)([[ZIG_NONNULL]] JSC::JSGlobalObject* arg0, void* ctx, [[ZIG_NONNULL]] ZigString* arg2, JSC::EncodedJSValue JSValue3, bool isSymbol, bool isPrivateSymbol))

{
    JSC::JSValue value = JSC::JSValue::decode(JSValue0);
    JSC::JSObject* object = value.getObject();
    if (!object)
        return;

    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    JSC::PropertyNameArrayBuilder properties(vm, PropertyNameMode::StringsAndSymbols, PrivateSymbolMode::Exclude);
    {

        object->methodTable()->getOwnPropertyNames(object, globalObject, properties, DontEnumPropertiesMode::Exclude);
        if (scope.exception()) [[unlikely]] {
            (void)scope.tryClearException();
            return;
        }
    }

    auto vector = properties.data()->propertyNameVector();
    std::sort(vector.begin(), vector.end(), [&](Identifier a, Identifier b) -> bool {
        const WTF::StringImpl* aImpl = a.isSymbol() && !a.isPrivateName() ? a.impl() : a.string().impl();
        const WTF::StringImpl* bImpl = b.isSymbol() && !b.isPrivateName() ? b.impl() : b.string().impl();
        return codePointCompare(aImpl, bImpl) < 0;
    });
    auto clientData = WebCore::clientData(vm);

    for (auto property : vector) {
        if (property.isNull()) [[unlikely]]
            continue;

        // ignore constructor
        if (property == vm.propertyNames->constructor || clientData->builtinNames().bunNativePtrPrivateName() == property)
            continue;

        JSC::PropertySlot slot(object, PropertySlot::InternalMethodType::Get);
        bool hasProperty = object->getPropertySlot(globalObject, property, slot);
        (void)scope.tryClearException();
        if (!hasProperty) {
            continue;
        }

        if ((slot.attributes() & PropertyAttribute::DontEnum) != 0) {
            if (property == vm.propertyNames->underscoreProto
                || property == vm.propertyNames->toStringTagSymbol)
                continue;
        }

        JSC::JSValue propertyValue = jsUndefined();
        if ((slot.attributes() & PropertyAttribute::DontEnum) != 0) {
            if ((slot.attributes() & PropertyAttribute::Accessor) != 0) {
                propertyValue = slot.getPureResult();
            } else if (slot.attributes() & PropertyAttribute::BuiltinOrFunction) {
                propertyValue = slot.getValue(globalObject, property);
            } else if (slot.isCustom()) {
                propertyValue = slot.getValue(globalObject, property);
            } else if (slot.isValue()) {
                propertyValue = slot.getValue(globalObject, property);
            } else if (object->getOwnPropertySlot(object, globalObject, property, slot)) {
                propertyValue = slot.getValue(globalObject, property);
            }
        } else if ((slot.attributes() & PropertyAttribute::Accessor) != 0) {
            propertyValue = slot.getPureResult();
        } else {
            propertyValue = slot.getValue(globalObject, property);
        }

        if (scope.exception()) [[unlikely]] {
            (void)scope.tryClearException();
            continue;
        }

        const WTF::StringImpl* name = property.isSymbol() && !property.isPrivateName() ? property.impl() : property.string().impl();
        ZigString key = toZigString(name);

        JSC::EnsureStillAliveScope ensureStillAliveScope(propertyValue);
        // TODO: properly propagate exception upwards
        iter(globalObject, arg2, &key, JSC::JSValue::encode(propertyValue), property.isSymbol(), property.isPrivateName());
        RETURN_IF_EXCEPTION(scope, );
    }
    properties.releaseData();
}

[[ZIG_EXPORT(nothrow)]] bool JSC__JSValue__isConstructor(JSC::EncodedJSValue JSValue0)
{
    JSValue value = JSValue::decode(JSValue0);
    return value.isConstructor();
}

bool JSC__JSValue__isInstanceOf(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue JSValue1)
{
    VM& vm = globalObject->vm();

    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    JSValue jsValue = JSValue::decode(JSValue0);
    JSValue jsValue1 = JSValue::decode(JSValue1);
    if (!jsValue1.isObject()) [[unlikely]] {
        return false;
    }
    JSObject* jsConstructor = JSC::asObject(jsValue1);
    if (!jsConstructor->structure()->typeInfo().implementsHasInstance()) [[unlikely]]
        return false;
    bool result = jsConstructor->hasInstance(globalObject, jsValue);

    RETURN_IF_EXCEPTION(scope, {});

    return result;
}

extern "C" JSC::EncodedJSValue JSC__JSValue__createRopeString(JSC::EncodedJSValue JSValue0, JSC::EncodedJSValue JSValue1, JSC::JSGlobalObject* globalObject)
{
    return JSValue::encode(JSC::jsString(globalObject, JSC::JSValue::decode(JSValue0).toString(globalObject), JSC::JSValue::decode(JSValue1).toString(globalObject)));
}

extern "C" size_t JSC__VM__blockBytesAllocated(JSC::VM* vm)
{
#if ENABLE(RESOURCE_USAGE)
    return vm->heap.blockBytesAllocated() + vm->heap.extraMemorySize();
#else
    return 0;
#endif
}
extern "C" size_t JSC__VM__externalMemorySize(JSC::VM* vm)
{
#if ENABLE(RESOURCE_USAGE)
    return vm->heap.externalMemorySize();
#else
    return 0;
#endif
}

extern "C" void JSC__JSGlobalObject__queueMicrotaskJob(JSC::JSGlobalObject* arg0, JSC::EncodedJSValue JSValue1, JSC::EncodedJSValue JSValue3, JSC::EncodedJSValue JSValue4)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(arg0);
    JSValue microtaskArgs[] = {
        JSValue::decode(JSValue1),
        globalObject->m_asyncContextData.get()->getInternalField(0),
        JSValue::decode(JSValue3),
        JSValue::decode(JSValue4)
    };

    if (microtaskArgs[1].isEmpty()) {
        microtaskArgs[1] = jsUndefined();
    }

    if (microtaskArgs[2].isEmpty()) {
        microtaskArgs[2] = jsUndefined();
    }

    if (microtaskArgs[3].isEmpty()) {
        microtaskArgs[3] = jsUndefined();
    }
#if ASSERT_ENABLED
    auto& vm = globalObject->vm();
    if (microtaskArgs[0].isCell()) {
        JSC::Integrity::auditCellFully(vm, microtaskArgs[0].asCell());
        if (!microtaskArgs[0].inherits<AsyncContextFrame>()) {
            ASSERT_WITH_MESSAGE(microtaskArgs[0].isCallable(), "queueMicrotask must be called with an async context frame or a callable.");
        }
    }
    if (microtaskArgs[1].isCell()) {
        JSC::Integrity::auditCellFully(vm, microtaskArgs[1].asCell());
    }
    if (microtaskArgs[2].isCell()) {
        JSC::Integrity::auditCellFully(vm, microtaskArgs[2].asCell());
    }
    if (microtaskArgs[3].isCell()) {
        JSC::Integrity::auditCellFully(vm, microtaskArgs[3].asCell());
    }

#endif

    // BunPerformMicrotaskJob: job, asyncContext, arg0, arg1
    JSC::QueuedTask task { nullptr, JSC::InternalMicrotask::BunPerformMicrotaskJob, 0, globalObject, WTF::move(microtaskArgs[0]), WTF::move(microtaskArgs[1]), WTF::move(microtaskArgs[2]), WTF::move(microtaskArgs[3]) };
    globalObject->vm().queueMicrotask(WTF::move(task));
}

extern "C" WebCore::AbortSignal* WebCore__AbortSignal__new(JSC::JSGlobalObject* globalObject)
{
    Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    auto* context = thisObject->scriptExecutionContext();
    RefPtr<WebCore::AbortSignal> abortSignal = WebCore::AbortSignal::create(context);
    return abortSignal.leakRef();
}

extern "C" JSC::EncodedJSValue WebCore__AbortSignal__create(JSC::JSGlobalObject* globalObject)
{
    Zig::GlobalObject* thisObject = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    auto* context = thisObject->scriptExecutionContext();
    auto abortSignal = WebCore::AbortSignal::create(context);

    return JSValue::encode(toJSNewlyCreated<IDLInterface<WebCore::AbortSignal>>(*globalObject, *uncheckedDowncast<JSDOMGlobalObject>(globalObject), WTF::move(abortSignal)));
}
extern "C" JSC::EncodedJSValue WebCore__AbortSignal__toJS(WebCore::AbortSignal* arg0, JSC::JSGlobalObject* globalObject)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);

    return JSValue::encode(toJS<IDLInterface<WebCore::AbortSignal>>(*globalObject, *uncheckedDowncast<JSDOMGlobalObject>(globalObject), *abortSignal));
}

extern "C" void WebCore__AbortSignal__incrementPendingActivity(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    abortSignal->incrementPendingActivityCount();
}

extern "C" void WebCore__AbortSignal__decrementPendingActivity(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    abortSignal->decrementPendingActivityCount();
}

extern "C" void WebCore__AbortSignal__releaseTimeoutIfUnobserved(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    abortSignal->releaseTimeoutIfUnobserved();
}

extern "C" void WebCore__AbortSignal__cancelTimer(WebCore::AbortSignal* abortSignal)
{
    abortSignal->cancelTimer();
}

extern "C" WebCore::AbortSignal* WebCore__AbortSignal__signal(WebCore::AbortSignal* arg0, JSC::JSGlobalObject* globalObject, uint8_t reason)
{

    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    abortSignal->signalAbort(
        globalObject,
        static_cast<WebCore::CommonAbortReason>(reason));
    ;
    return arg0;
}

extern "C" WebCore::AbortSignal* WebCore__AbortSignal__signalWithValue(WebCore::AbortSignal* arg0, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue reason)
{
    (void)globalObject;
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    abortSignal->signalAbort(JSC::JSValue::decode(reason));
    return arg0;
}

extern "C" JSC::EncodedJSValue WebCore__AbortSignal__reasonIfAborted(WebCore::AbortSignal* signal, JSC::JSGlobalObject* globalObject, CommonAbortReason* reason)
{
    if (signal->aborted()) {
        *reason = signal->commonReason();
        if (signal->commonReason() != WebCore::CommonAbortReason::None) {
            return JSValue::encode(jsUndefined());
        }

        return JSValue::encode(signal->jsReason(*globalObject));
    }

    return {};
}

extern "C" bool WebCore__AbortSignal__aborted(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    return abortSignal->aborted();
}

extern "C" JSC::EncodedJSValue WebCore__AbortSignal__abortReason(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    return JSC::JSValue::encode(abortSignal->reason().getValue(jsNull()));
}

extern "C" JSC::EncodedJSValue WebCore__AbortSignal__jsReason(WebCore::AbortSignal* signal, JSC::JSGlobalObject* globalObject)
{
    return JSC::JSValue::encode(signal->jsReason(*globalObject));
}

extern "C" WebCore::AbortSignalTimeout WebCore__AbortSignal__getTimeout(WebCore::AbortSignal* arg0)
{
    WebCore::AbortSignal* abortSignal = reinterpret_cast<WebCore::AbortSignal*>(arg0);
    if (!abortSignal->hasActiveTimeoutTimer()) {
        return nullptr;
    }
    return abortSignal->getTimeout();
}

extern "C" WebCore::AbortSignal* WebCore__AbortSignal__ref(WebCore::AbortSignal* abortSignal)
{
    abortSignal->ref();
    return abortSignal;
}

extern "C" void WebCore__AbortSignal__unref(WebCore::AbortSignal* abortSignal)
{
    abortSignal->deref();
}

extern "C" void WebCore__AbortSignal__cleanNativeBindings(WebCore::AbortSignal* abortSignal, void* arg1)
{
    abortSignal->cleanNativeBindings(arg1);
}

extern "C" WebCore::AbortSignal* WebCore__AbortSignal__addListener(WebCore::AbortSignal* abortSignal, void* ctx, void (*callback)(void* ctx, JSC::EncodedJSValue reason))
{
    if (abortSignal->aborted()) {
        callback(ctx, JSC::JSValue::encode(abortSignal->reason().getValue(jsNull())));
        return abortSignal;
    }
    abortSignal->addNativeCallback(std::make_tuple(ctx, callback));
    return abortSignal;
}
extern "C" WebCore::AbortSignal* WebCore__AbortSignal__fromJS(JSC::EncodedJSValue value)
{
    JSC::JSValue decodedValue = JSC::JSValue::decode(value);
    if (decodedValue.isEmpty())
        return nullptr;
    WebCore::JSAbortSignal* object = dynamicDowncast<WebCore::JSAbortSignal>(decodedValue);
    if (!object)
        return nullptr;

    return reinterpret_cast<WebCore::AbortSignal*>(&object->wrapped());
}

CPP_DECL double JSC__JSValue__getUnixTimestamp(JSC::EncodedJSValue timeValue)
{
    JSC::JSValue decodedValue = JSC::JSValue::decode(timeValue);
    JSC::DateInstance* date = dynamicDowncast<JSC::DateInstance>(decodedValue);
    if (!date)
        return PNaN;

    double number = date->internalNumber();

    return number;
}

extern "C" JSC::EncodedJSValue JSC__JSValue__getOwnByValue(JSC::EncodedJSValue value, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue propertyValue)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);
    JSC::JSObject* object = JSValue::decode(value).getObject();
    JSC::JSValue property = JSValue::decode(propertyValue);
    uint32_t index;

    PropertySlot slot(object, PropertySlot::InternalMethodType::GetOwnProperty);
    if (property.getUInt32(index)) {
        if (!object->getOwnPropertySlotByIndex(object, globalObject, index, slot))
            return {};

        RETURN_IF_EXCEPTION(scope, {});

        return JSC::JSValue::encode(slot.getValue(globalObject, index));
    } else {
        auto propertyName = property.toPropertyKey(globalObject);
        RETURN_IF_EXCEPTION(scope, {});
        if (!object->getOwnNonIndexPropertySlot(vm, object->structure(), propertyName, slot))
            return {};

        RETURN_IF_EXCEPTION(scope, {});

        return JSC::JSValue::encode(slot.getValue(globalObject, propertyName));
    }
}

extern "C" [[ZIG_EXPORT(check_slow)]] double Bun__parseDate(JSC::JSGlobalObject* globalObject, BunString* str)
{
    auto& vm = JSC::getVM(globalObject);
    return vm.dateCache.parseDate(globalObject, vm, str->toWTFString());
}

extern "C" [[ZIG_EXPORT(check_slow)]] double Bun__gregorianDateTimeToMS(JSC::JSGlobalObject* globalObject, int year, int month, int day, int hour, int minute, int second, int millisecond, bool localTime)
{
    auto& vm = JSC::getVM(globalObject);
    return vm.dateCache.gregorianDateTimeToMS(year, month - 1, day, hour, minute, second, millisecond, localTime ? WTF::TimeType::LocalTime : WTF::TimeType::UTCTime);
}

extern "C" [[ZIG_EXPORT(nothrow)]] void Bun__msToGregorianDateTime(JSC::JSGlobalObject* globalObject, double ms, bool localTime,
    int* year, int* month, int* day, int* hour, int* minute, int* second, int* weekday)
{
    auto& vm = JSC::getVM(globalObject);
    auto dt = vm.dateCache.msToGregorianDateTime(ms, localTime ? WTF::TimeType::LocalTime : WTF::TimeType::UTCTime);
    *year = dt.year();
    *month = dt.month() + 1;
    *day = dt.monthDay();
    *hour = dt.hour();
    *minute = dt.minute();
    *second = dt.second();
    *weekday = dt.weekDay();
}

namespace {
struct UCalendar;
typedef int32_t BunUCalendarType;
typedef int32_t BunUCalendarDateFields;
constexpr BunUCalendarType BUN_UCAL_GREGORIAN = 1;
constexpr BunUCalendarDateFields BUN_UCAL_ZONE_OFFSET = 15;
constexpr BunUCalendarDateFields BUN_UCAL_DST_OFFSET = 16;
}

U_CAPI int32_t U_EXPORT2 ucal_getCanonicalTimeZoneID(const UChar* id, int32_t len, UChar* result, int32_t resultCapacity, UBool* isSystemID, UErrorCode* status);
U_CAPI UCalendar* U_EXPORT2 ucal_open(const UChar* zoneID, int32_t len, const char* locale, BunUCalendarType type, UErrorCode* status);
U_CAPI void U_EXPORT2 ucal_close(UCalendar* cal);
U_CAPI void U_EXPORT2 ucal_setMillis(UCalendar* cal, double dateTime, UErrorCode* status);
U_CAPI int32_t U_EXPORT2 ucal_get(const UCalendar* cal, BunUCalendarDateFields field, UErrorCode* status);

static double bunCronTzOffsetMs(UCalendar* cal, double ms)
{
    UErrorCode status = U_ZERO_ERROR;
    ucal_setMillis(cal, ms, &status);
    if (U_FAILURE(status))
        return 0.0;
    int32_t zoneOff = ucal_get(cal, BUN_UCAL_ZONE_OFFSET, &status);
    int32_t dstOff = ucal_get(cal, BUN_UCAL_DST_OFFSET, &status);
    if (U_FAILURE(status))
        return 0.0;
    return static_cast<double>(zoneOff) + static_cast<double>(dstOff);
}

extern "C" void* Bun__CronTz__open(const uint8_t* name, size_t len)
{
    if (!name || len == 0 || len > 128)
        return nullptr;
    UChar idBuf[128];
    for (size_t i = 0; i < len; ++i) {
        if (name[i] >= 0x80)
            return nullptr;
        idBuf[i] = static_cast<UChar>(name[i]);
    }
    UChar canonical[128];
    UBool isSystemID = 0;
    UErrorCode status = U_ZERO_ERROR;
    int32_t canonLen = ucal_getCanonicalTimeZoneID(idBuf, static_cast<int32_t>(len), canonical, 128, &isSystemID, &status);
    if (U_FAILURE(status) || !isSystemID || canonLen <= 0)
        return nullptr;
    status = U_ZERO_ERROR;
    UCalendar* cal = ucal_open(canonical, canonLen, "en_US", BUN_UCAL_GREGORIAN, &status);
    if (U_FAILURE(status) || !cal) {
        if (cal) ucal_close(cal);
        return nullptr;
    }
    return cal;
}

extern "C" void Bun__CronTz__close(void* cal)
{
    if (cal)
        ucal_close(static_cast<UCalendar*>(cal));
}

extern "C" void Bun__msToGregorianDateTimeInZone(JSC::JSGlobalObject* globalObject, double ms, void* calPtr,
    int* year, int* month, int* day, int* hour, int* minute, int* second, int* weekday)
{
    auto& vm = JSC::getVM(globalObject);
    double offsetMs = bunCronTzOffsetMs(static_cast<UCalendar*>(calPtr), ms);
    auto dt = vm.dateCache.msToGregorianDateTime(ms + offsetMs, WTF::TimeType::UTCTime);
    *year = dt.year();
    *month = dt.month() + 1;
    *day = dt.monthDay();
    *hour = dt.hour();
    *minute = dt.minute();
    *second = dt.second();
    *weekday = dt.weekDay();
}

extern "C" double Bun__gregorianDateTimeToMSInZone(JSC::JSGlobalObject* globalObject,
    int year, int month, int day, int hour, int minute, int second, int millisecond, void* calPtr)
{
    auto& vm = JSC::getVM(globalObject);
    double utcGuess = vm.dateCache.gregorianDateTimeToMS(year, month - 1, day, hour, minute, second, millisecond, WTF::TimeType::UTCTime);
    if (std::isnan(utcGuess))
        return utcGuess;
    UCalendar* cal = static_cast<UCalendar*>(calPtr);
    double off1 = bunCronTzOffsetMs(cal, utcGuess);
    double candidate = utcGuess - off1;
    double off2 = bunCronTzOffsetMs(cal, candidate);
    if (off1 != off2) {
        double candidate2 = utcGuess - off2;
        double off3 = bunCronTzOffsetMs(cal, candidate2);
        if (off3 == off2)
            candidate = candidate2;
    }
    return candidate;
}

extern "C" EncodedJSValue JSC__JSValue__dateInstanceFromNumber(JSC::JSGlobalObject* globalObject, double unixTimestamp)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::DateInstance* date = JSC::DateInstance::create(vm, globalObject->dateStructure(), unixTimestamp);
    return JSValue::encode(date);
}

extern "C" EncodedJSValue JSC__JSValue__dateInstanceFromNullTerminatedString(JSC::JSGlobalObject* globalObject, const Latin1Character* nullTerminatedChars)
{
    double dateSeconds = WTF::parseDate(std::span<const Latin1Character>(nullTerminatedChars, strlen(reinterpret_cast<const char*>(nullTerminatedChars))));
    JSC::DateInstance* date = JSC::DateInstance::create(globalObject->vm(), globalObject->dateStructure(), dateSeconds);

    return JSValue::encode(date);
}

// this is largely copied from dateProtoFuncToISOString
extern "C" int JSC__JSValue__toISOString(JSC::JSGlobalObject* globalObject, EncodedJSValue dateValue, char* buf)
{
    char buffer[64];
    JSC::DateInstance* thisDateObj = dynamicDowncast<JSC::DateInstance>(JSC::JSValue::decode(dateValue));
    if (!thisDateObj)
        return -1;

    if (!std::isfinite(thisDateObj->internalNumber()))
        return -1;

    auto& vm = JSC::getVM(globalObject);

    int len = static_cast<int>(Bun::toISOString(vm, thisDateObj->internalNumber(), buffer));
    if (len > 0) {
        memcpy(buf, buffer, std::min(len, 28));
    }
    return len;
}

extern "C" int JSC__JSValue__DateNowISOString(JSC::JSGlobalObject* globalObject, char* buf)
{
    char buffer[29];
    JSC::DateInstance* thisDateObj = JSC::DateInstance::create(globalObject->vm(), globalObject->dateStructure(), globalObject->jsDateNow());

    if (!std::isfinite(thisDateObj->internalNumber()))
        return -1;

    auto& vm = JSC::getVM(globalObject);

    auto gregorianDateTime = thisDateObj->gregorianDateTimeUTC(vm.dateCache);
    if (!gregorianDateTime)
        return -1;

    // If the year is outside the bounds of 0 and 9999 inclusive we want to use the extended year format (ES 15.9.1.15.1).
    int ms = static_cast<int>(fmod(thisDateObj->internalNumber(), msPerSecond));
    if (ms < 0)
        ms += msPerSecond;

    int charactersWritten;
    if (gregorianDateTime.year() > 9999 || gregorianDateTime.year() < 0)
        charactersWritten = snprintf(buffer, sizeof(buffer), "%+07d-%02d-%02dT%02d:%02d:%02d.%03dZ", gregorianDateTime.year(), gregorianDateTime.month() + 1, gregorianDateTime.monthDay(), gregorianDateTime.hour(), gregorianDateTime.minute(), gregorianDateTime.second(), ms);
    else
        charactersWritten = snprintf(buffer, sizeof(buffer), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", gregorianDateTime.year(), gregorianDateTime.month() + 1, gregorianDateTime.monthDay(), gregorianDateTime.hour(), gregorianDateTime.minute(), gregorianDateTime.second(), ms);

    memcpy(buf, buffer, charactersWritten);

    ASSERT(charactersWritten > 0 && static_cast<unsigned>(charactersWritten) < sizeof(buffer));
    if (static_cast<unsigned>(charactersWritten) >= sizeof(buffer))
        return -1;

    return charactersWritten;
}

#pragma mark - WebCore::DOMFormData

CPP_DECL bool WebCore__DOMFormData__append(WebCore::DOMFormData* arg0, JSC::JSGlobalObject* arg1, ZigString* arg2, ZigString* arg3)
{
    auto name = toStringCopy(*arg2);
    auto value = toStringCopy(*arg3);
    if ((name.isEmpty() && arg2->len > 0) || (value.isEmpty() && arg3->len > 0)) {
        auto scope = DECLARE_THROW_SCOPE(arg1->vm());
        Bun::ERR::STRING_TOO_LONG(scope, arg1);
        return false;
    }
    auto result = arg0->append(WTF::move(name), WTF::move(value));
    if (result.hasException()) [[unlikely]] {
        auto scope = DECLARE_THROW_SCOPE(arg1->vm());
        propagateException(*arg1, scope, result.releaseException());
        return false;
    }
    return true;
}

CPP_DECL bool WebCore__DOMFormData__appendBlob(WebCore::DOMFormData* arg0, JSC::JSGlobalObject* arg1, ZigString* arg2, void* blobValueInner, ZigString* fileName)
{
    RefPtr<Blob> blob = WebCore::Blob::create(blobValueInner);
    auto result = arg0->append(toStringCopy(*arg2), blob, toStringCopy(*fileName));
    return !result.hasException();
}
CPP_DECL size_t WebCore__DOMFormData__count(WebCore::DOMFormData* arg0)
{
    return arg0->count();
}

extern "C" void DOMFormData__toQueryString(
    DOMFormData* formData,
    void* ctx,
    void (*callback)(void* ctx, ZigString* encoded))
{
    auto str = formData->toURLEncodedString();
    ZigString encoded = toZigString(str);
    callback(ctx, &encoded);
}

CPP_DECL JSC::EncodedJSValue WebCore__DOMFormData__createFromURLQuery(JSC::JSGlobalObject* arg0, ZigString* arg1)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(arg0);
    // don't need to copy the string because it internally does.
    auto str = toString(*arg1);
    // toString() in helpers.h returns an empty string when the input exceeds
    // String::MaxLength or Bun's synthetic allocation limit. This is the only
    // condition under which toString() returns empty for non-empty input.
    if (str.isEmpty() && arg1->len > 0) {
        auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
        return Bun::ERR::STRING_TOO_LONG(scope, globalObject);
    }
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    auto formData = DOMFormData::create(globalObject->scriptExecutionContext(), WTF::move(str));
    if (formData.hasException()) [[unlikely]] {
        propagateException(*arg0, scope, formData.releaseException());
        return JSC::JSValue::encode(JSC::JSValue());
    }
    return JSValue::encode(toJSNewlyCreated(arg0, globalObject, formData.releaseReturnValue()));
}

CPP_DECL JSC::EncodedJSValue WebCore__DOMFormData__create(JSC::JSGlobalObject* arg0)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(arg0);
    auto formData = DOMFormData::create(globalObject->scriptExecutionContext());
    return JSValue::encode(toJSNewlyCreated(arg0, globalObject, WTF::move(formData)));
}

CPP_DECL WebCore::DOMFormData* WebCore__DOMFormData__fromJS(JSC::EncodedJSValue JSValue1)
{
    return WebCoreCast<WebCore::JSDOMFormData, WebCore::DOMFormData>(JSValue1);
}

#pragma mark - JSC::JSMap

CPP_DECL [[ZIG_EXPORT(nothrow)]] JSC::EncodedJSValue JSC__JSMap__create(JSC::JSGlobalObject* arg0)
{
    return JSC::JSValue::encode(JSC::JSMap::create(arg0->vm(), arg0->mapStructure()));
}

// JSMap::get never returns JSValue::zero, even in the case of an exception. The
// best we can, therefore, do is manually test for exceptions.
// NOLINTNEXTLINE(bun-bindgen-force-zero_is_throw-for-jsvalue)
CPP_DECL [[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue JSC__JSMap__get(JSC::JSMap* map, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    auto& vm = JSC::getVM(arg1);
    const JSC::JSValue key = JSC::JSValue::decode(JSValue2);

    // JSMap::get never returns JSValue::zero, even in the case of an exception.
    // It will return JSValue::undefined and set an exception on the VM.
    auto scope = DECLARE_THROW_SCOPE(vm);
    const JSValue value = map->get(arg1, key);
    RETURN_IF_EXCEPTION(scope, {});
    return JSC::JSValue::encode(value);
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] bool JSC__JSMap__has(JSC::JSMap* map, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    const JSC::JSValue value = JSC::JSValue::decode(JSValue2);
    return map->has(arg1, value);
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] bool JSC__JSMap__remove(JSC::JSMap* map, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2)
{
    const JSC::JSValue value = JSC::JSValue::decode(JSValue2);
    return map->remove(arg1, value);
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] void JSC__JSMap__clear(JSC::JSMap* map, JSC::JSGlobalObject* arg1)
{
    map->clear(arg1);
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] void JSC__JSMap__set(JSC::JSMap* map, JSC::JSGlobalObject* arg1, JSC::EncodedJSValue JSValue2, JSC::EncodedJSValue JSValue3)
{
    map->set(arg1, JSC::JSValue::decode(JSValue2), JSC::JSValue::decode(JSValue3));
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] uint32_t JSC__JSMap__size(JSC::JSMap* map, JSC::JSGlobalObject* arg1)
{
    return map->size();
}

CPP_DECL void JSC__VM__setControlFlowProfiler(JSC::VM* vm, bool isEnabled)
{
    if (isEnabled) {
        vm->enableControlFlowProfiler();
    } else {
        vm->disableControlFlowProfiler();
    }
}

CPP_DECL void JSC__VM__performOpportunisticallyScheduledTasks(JSC::VM* vm, double until)
{
    vm->performOpportunisticallyScheduledTasks(ApproximateTime::now() + Seconds(until), {});
}

extern "C" EncodedJSValue JSC__createError(JSC::JSGlobalObject* globalObject, const BunString* str)
{
    return JSValue::encode(JSC::createError(globalObject, str->toWTFString(BunString::ZeroCopy)));
}

extern "C" EncodedJSValue JSC__createTypeError(JSC::JSGlobalObject* globalObject, const BunString* str)
{
    return JSValue::encode(JSC::createTypeError(globalObject, str->toWTFString(BunString::ZeroCopy)));
}

extern "C" EncodedJSValue JSC__createRangeError(JSC::JSGlobalObject* globalObject, const BunString* str)
{
    return JSValue::encode(JSC::createRangeError(globalObject, str->toWTFString(BunString::ZeroCopy)));
}

extern "C" EncodedJSValue ExpectMatcherUtils__getSingleton(JSC::JSGlobalObject* globalObject_)
{
    Zig::GlobalObject* globalObject = static_cast<Zig::GlobalObject*>(globalObject_);
    return JSValue::encode(globalObject->m_testMatcherUtilsObject.getInitializedOnMainThread(globalObject));
}

extern "C" EncodedJSValue Expect__getPrototype(JSC::JSGlobalObject* globalObject)
{
    return JSValue::encode(static_cast<Zig::GlobalObject*>(globalObject)->JSExpectPrototype());
}

extern "C" EncodedJSValue ExpectStatic__getPrototype(JSC::JSGlobalObject* globalObject)
{
    return JSValue::encode(static_cast<Zig::GlobalObject*>(globalObject)->JSExpectStaticPrototype());
}

extern "C" EncodedJSValue JSFunction__createFromZig(
    JSC::JSGlobalObject* global,
    BunString fn_name,
    NativeFunction implementation,
    unsigned arg_count,
    ImplementationVisibility implementation_visibility,
    Intrinsic intrinsic,
    NativeFunction constructorOrNull)
{
    VM& vm = global->vm();
    auto name = fn_name.toWTFString();
    return JSValue::encode(JSFunction::create(
        vm,
        global,
        arg_count,
        name,
        implementation,
        implementation_visibility,
        intrinsic,
        constructorOrNull ? constructorOrNull : JSC::callHostFunctionAsConstructor,
        nullptr));
}

extern "C" EncodedJSValue JSArray__constructArray(
    JSC::JSGlobalObject* global,
    const JSValue* values,
    size_t values_len)
{
    return JSValue::encode(
        JSC::constructArray(global, (ArrayAllocationProfile*)nullptr, values, values_len));
}

extern "C" EncodedJSValue JSArray__constructEmptyArray(
    JSC::JSGlobalObject* global,
    size_t len)
{
    return JSValue::encode(JSC::constructEmptyArray(global, (ArrayAllocationProfile*)nullptr, len));
}

extern "C" bool JSGlobalObject__hasException(JSC::JSGlobalObject* globalObject)
{
    return DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm()).exception() != 0;
}

extern "C" void JSGlobalObject__clearException(JSC::JSGlobalObject* globalObject)
{
    (void)DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm()).tryClearException();
}

extern "C" bool JSGlobalObject__clearExceptionExceptTermination(JSC::JSGlobalObject* globalObject)
{
    return DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm()).clearExceptionExceptTermination();
}

extern "C" JSC::EncodedJSValue JSGlobalObject__tryTakeException(JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm());

    if (auto exception = scope.exception()) {
        (void)scope.tryClearException();
        return JSC::JSValue::encode(exception->value());
    }

    return {};
}

extern "C" JSC::EncodedJSValue JSGlobalObject__tryTakeExceptionCell(JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(globalObject->vm());

    if (auto exception = scope.exception()) {
        (void)scope.tryClearException();
        return JSC::JSValue::encode(exception);
    }

    return {};
}

CPP_DECL bool JSC__GetterSetter__isGetterNull(JSC::GetterSetter* gettersetter)
{
    return gettersetter->isGetterNull();
}

CPP_DECL bool JSC__GetterSetter__isSetterNull(JSC::GetterSetter* gettersetter)
{
    return gettersetter->isSetterNull();
}

CPP_DECL [[ZIG_EXPORT(nothrow)]] bool JSC__CustomGetterSetter__isGetterNull(JSC::CustomGetterSetter* gettersetter)
{
    return gettersetter->getter() == nullptr;
}

CPP_DECL [[ZIG_EXPORT(nothrow)]] bool JSC__CustomGetterSetter__isSetterNull(JSC::CustomGetterSetter* gettersetter)
{
    return gettersetter->setter() == nullptr;
}

CPP_DECL JSC::EncodedJSValue Bun__ProxyObject__getInternalField(JSC::EncodedJSValue value, uint32_t id)
{
    return JSValue::encode(uncheckedDowncast<ProxyObject>(JSValue::decode(value))->internalField((ProxyObject::Field)id).get());
}

CPP_DECL [[ZIG_EXPORT(nothrow)]] void JSC__SourceProvider__deref(JSC::SourceProvider* provider)
{
    provider->deref();
}

CPP_DECL bool Bun__CallFrame__isFromBunMain(JSC::CallFrame* callFrame, JSC::VM* vm)
{
    auto source = callFrame->callerSourceOrigin(*vm);

    if (source.isNull())
        return false;
    return source.string() == "builtin://bun/main"_s;
}

CPP_DECL void Bun__CallFrame__getCallerSrcLoc(JSC::CallFrame* callFrame, JSC::JSGlobalObject* globalObject, BunString* outSourceURL, unsigned int* outLine, unsigned int* outColumn)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::LineColumn lineColumn;
    String sourceURL;

    JSC::StackVisitor::visit(callFrame, vm, [&](JSC::StackVisitor& visitor) -> WTF::IterationStatus {
        if (Zig::isImplementationVisibilityPrivate(visitor))
            return WTF::IterationStatus::Continue;

        if (visitor->hasLineAndColumnInfo()) {

            lineColumn = visitor->computeLineAndColumn();

            sourceURL = Zig::sourceURL(visitor);

            return WTF::IterationStatus::Done;
        }

        return WTF::IterationStatus::Continue;
    });

    if (!sourceURL.isEmpty() and lineColumn.line > 0) {
        OrdinalNumber originalLine = OrdinalNumber::fromOneBasedInt(lineColumn.line);
        OrdinalNumber originalColumn = OrdinalNumber::fromOneBasedInt(lineColumn.column);

        Bun::OwnedZigStackFrames remappedFrames(1);
        ZigStackFrame& remappedFrame = remappedFrames[0];
        remappedFrame.position.line_zero_based = originalLine.zeroBasedInt();
        remappedFrame.position.column_zero_based = originalColumn.zeroBasedInt();
        remappedFrame.source_url = Bun::toStringRef(sourceURL);

        remappedFrames.remap(Bun::vm(globalObject));

        sourceURL = remappedFrame.source_url.toWTFString();
        lineColumn.line = OrdinalNumber::fromZeroBasedInt(remappedFrame.position.line_zero_based).oneBasedInt();
        lineColumn.column = OrdinalNumber::fromZeroBasedInt(remappedFrame.position.column_zero_based).oneBasedInt();
    }

    *outSourceURL = Bun::toStringRef(sourceURL);
    *outLine = lineColumn.line;
    *outColumn = lineColumn.column;
}

extern "C" EncodedJSValue Bun__JSObject__getCodePropertyVMInquiry(JSC::JSGlobalObject* global, JSC::JSObject* object)
{
    if (!object) [[unlikely]] {
        return {};
    }

    auto& vm = global->vm();
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);
    if (object->type() == JSC::ProxyObjectType) [[unlikely]] {
        return {};
    }

    auto& builtinNames = WebCore::builtinNames(vm);

    PropertySlot slot(object, PropertySlot::InternalMethodType::VMInquiry, &vm);
    scope.assertNoExceptionExceptTermination();
    auto has = object->getNonIndexPropertySlot(global, builtinNames.codePublicName(), slot);
    scope.assertNoExceptionExceptTermination();
    if (!has) {
        return {};
    }

    if (slot.isAccessor() || slot.isCustom()) {
        return {};
    }

    return JSValue::encode(slot.getPureResult());
}

extern "C" void Bun__JSValue__unprotect(JSC::EncodedJSValue encodedValue)
{
    JSC::JSValue value = JSC::JSValue::decode(encodedValue);
    if (value && value.isCell()) [[likely]] {
        JSCell* cell = value.asCell();

        // Necessary if we're inside a finalizer due to an assertion.
        JSLockHolder lock(cell->vm());

        gcUnprotect(cell);
    }
}

extern "C" void Bun__JSValue__protect(JSC::EncodedJSValue encodedValue)
{
    JSC::JSValue value = JSC::JSValue::decode(encodedValue);
    if (value && value.isCell()) [[likely]] {
        JSCell* cell = value.asCell();
        gcProtect(cell);
    }
}
#if ASSERT_ENABLED
CPP_DECL const char* Bun__CallFrame__describeFrame(JSC::CallFrame* callFrame)
{
    return callFrame->describeFrame();
}
#endif

extern "C" double Bun__JSC__operationMathPow(double x, double y)
{
    return operationMathPow(x, y);
}

#if !ENABLE(EXCEPTION_SCOPE_VERIFICATION)
extern "C" [[ZIG_EXPORT(nothrow)]] bool Bun__RETURN_IF_EXCEPTION(JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());
    RETURN_IF_EXCEPTION(scope, true);
    return false;
}
#endif

CPP_DECL [[ZIG_EXPORT(zero_is_throw)]] JSC::EncodedJSValue Bun__JSValue__bind(JSC::EncodedJSValue functionToBindEncoded, JSC::JSGlobalObject* globalObject, JSC::EncodedJSValue bindThisArgEncoded, const BunString* name, double length, JSC::EncodedJSValue* args, size_t args_len)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());

    JSC::JSValue value = JSC::JSValue::decode(functionToBindEncoded);
    if (!value.isCallable() || !value.isObject()) {
        throwTypeError(globalObject, scope, "bind() called on non-callable"_s);
        RELEASE_AND_RETURN(scope, {});
    }

    SourceCode bindSourceCode = makeSource("bind"_s, SourceOrigin(), SourceTaintedOrigin::Untainted);
    JSC::JSObject* valueObject = value.getObject();
    JSC::JSValue bound = JSC::JSValue::decode(bindThisArgEncoded);
    auto boundFunction = JSBoundFunction::create(globalObject->vm(), globalObject, valueObject, bound, ArgList(args, args_len), length, jsString(globalObject->vm(), name->toWTFString()), bindSourceCode);
    RELEASE_AND_RETURN(scope, JSC::JSValue::encode(boundFunction));
}

CPP_DECL [[ZIG_EXPORT(check_slow)]] void Bun__JSValue__setPrototypeDirect(JSC::EncodedJSValue valueEncoded, JSC::EncodedJSValue prototypeEncoded, JSC::JSGlobalObject* globalObject)
{
    auto scope = DECLARE_THROW_SCOPE(globalObject->vm());

    JSC::JSValue value = JSC::JSValue::decode(valueEncoded);
    JSC::JSValue prototype = JSC::JSValue::decode(prototypeEncoded);
    JSC::JSObject* valueObject = value.getObject();
    valueObject->setPrototypeDirect(globalObject->vm(), prototype);
    RELEASE_AND_RETURN(scope, );
    return;
}

CPP_DECL [[ZIG_EXPORT(nothrow)]] unsigned int Bun__CallFrame__getLineNumber(JSC::CallFrame* callFrame, JSC::JSGlobalObject* globalObject)
{
    auto& vm = JSC::getVM(globalObject);
    JSC::LineColumn lineColumn;
    String sourceURL;

    JSC::StackVisitor::visit(callFrame, vm, [&](JSC::StackVisitor& visitor) -> WTF::IterationStatus {
        if (Zig::isImplementationVisibilityPrivate(visitor))
            return WTF::IterationStatus::Continue;

        if (visitor->hasLineAndColumnInfo()) {
            String currentSourceURL = Zig::sourceURL(visitor);

            if (!currentSourceURL.startsWith("builtin://"_s) && !currentSourceURL.startsWith("node:"_s)) {
                lineColumn = visitor->computeLineAndColumn();
                sourceURL = currentSourceURL;
                return WTF::IterationStatus::Done;
            }
        }
        return WTF::IterationStatus::Continue;
    });

    if (!sourceURL.isEmpty() && lineColumn.line > 0) {
        Bun::OwnedZigStackFrames remappedFrames(1);
        ZigStackFrame& remappedFrame = remappedFrames[0];
        remappedFrame.position.line_zero_based = lineColumn.line - 1;
        remappedFrame.position.column_zero_based = lineColumn.column;
        remappedFrame.source_url = Bun::toStringRef(sourceURL);

        remappedFrames.remap(Bun::vm(globalObject));

        return remappedFrame.position.line_zero_based + 1;
    }

    return lineColumn.line;
}

// REPL evaluation function - evaluates JavaScript code in the global scope
// Returns the result value, or undefined if an exception was thrown
// If an exception is thrown, the exception value is stored in *exception
extern "C" JSC::EncodedJSValue Bun__REPL__evaluate(
    JSC::JSGlobalObject* globalObject,
    const unsigned char* sourcePtr,
    size_t sourceLen,
    const unsigned char* filenamePtr,
    size_t filenameLen,
    JSC::EncodedJSValue* exception)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_TOP_EXCEPTION_SCOPE(vm);

    WTF::String source = WTF::String::fromUTF8(std::span { sourcePtr, sourceLen });
    WTF::String filename = filenameLen > 0
        ? WTF::String::fromUTF8(std::span { filenamePtr, filenameLen })
        : "[repl]"_s;

    JSC::SourceCode sourceCode = JSC::makeSource(
        source,
        JSC::SourceOrigin {},
        JSC::SourceTaintedOrigin::Untainted,
        filename,
        WTF::TextPosition(),
        JSC::SourceProviderSourceType::Program);

    WTF::NakedPtr<JSC::Exception> evalException;
    JSC::JSValue result = JSC::evaluate(globalObject, sourceCode, globalObject->globalThis(), evalException);

    if (evalException) {
        *exception = JSC::JSValue::encode(evalException->value());
        // Set _error on the globalObject directly (not globalThis proxy)
        globalObject->putDirect(vm, JSC::Identifier::fromString(vm, "_error"_s), evalException->value());
        scope.clearException();
        return JSC::JSValue::encode(JSC::jsUndefined());
    }

    if (scope.exception()) {
        *exception = JSC::JSValue::encode(scope.exception()->value());
        // Set _error on the globalObject directly (not globalThis proxy)
        globalObject->putDirect(vm, JSC::Identifier::fromString(vm, "_error"_s), scope.exception()->value());
        scope.clearException();
        return JSC::JSValue::encode(JSC::jsUndefined());
    }

    // Note: _ is now set in Zig code (repl.zig) after extracting the value from
    // the REPL transform wrapper. We don't set it here anymore.

    return JSC::JSValue::encode(result);
}

// REPL completion function - gets completions for a partial property access
// Returns an array of completion strings, or undefined if no completions
extern "C" JSC::EncodedJSValue Bun__REPL__getCompletions(
    JSC::JSGlobalObject* globalObject,
    JSC::EncodedJSValue targetValue,
    const unsigned char* prefixPtr,
    size_t prefixLen)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    JSC::JSValue target = JSC::JSValue::decode(targetValue);
    if (!target || target.isUndefined() || target.isNull()) {
        target = globalObject->globalThis();
    }

    if (!target.isObject()) {
        JSObject* boxed = target.toObject(globalObject);
        RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));
        target = boxed;
    }

    WTF::String prefix = prefixLen > 0
        ? WTF::String::fromUTF8(std::span { prefixPtr, prefixLen })
        : WTF::String();

    JSC::JSObject* object = target.getObject();
    JSC::PropertyNameArrayBuilder propertyNames(vm, JSC::PropertyNameMode::Strings, JSC::PrivateSymbolMode::Exclude);
    object->getPropertyNames(globalObject, propertyNames, DontEnumPropertiesMode::Include);
    RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));

    JSC::JSArray* completions = JSC::constructEmptyArray(globalObject, nullptr, 0);
    RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));

    unsigned completionIndex = 0;
    for (const auto& propertyName : propertyNames) {
        WTF::String name = propertyName.string();
        if (prefix.isEmpty() || name.startsWith(prefix)) {
            completions->putDirectIndex(globalObject, completionIndex++, JSC::jsString(vm, name));
            RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));
        }
    }

    // Also check the prototype chain
    JSC::JSValue proto = object->getPrototype(globalObject);
    RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(completions));

    while (proto && proto.isObject()) {
        JSC::JSObject* protoObj = proto.getObject();
        JSC::PropertyNameArrayBuilder protoNames(vm, JSC::PropertyNameMode::Strings, JSC::PrivateSymbolMode::Exclude);
        protoObj->getPropertyNames(globalObject, protoNames, DontEnumPropertiesMode::Include);
        RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(completions));

        for (const auto& propertyName : protoNames) {
            WTF::String name = propertyName.string();
            if (prefix.isEmpty() || name.startsWith(prefix)) {
                completions->putDirectIndex(globalObject, completionIndex++, JSC::jsString(vm, name));
                RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(completions));
            }
        }

        proto = protoObj->getPrototype(globalObject);
        RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(completions));
    }

    return JSC::JSValue::encode(completions);
}

// Format a value for REPL output using util.inspect style
extern "C" JSC::EncodedJSValue Bun__REPL__formatValue(
    JSC::JSGlobalObject* globalObject,
    JSC::EncodedJSValue valueEncoded,
    int32_t depth,
    bool colors)
{
    auto& vm = JSC::getVM(globalObject);
    auto scope = DECLARE_THROW_SCOPE(vm);

    // Get the util.inspect function from the global object
    auto* bunGlobal = uncheckedDowncast<Zig::GlobalObject>(globalObject);
    JSC::JSValue inspectFn = bunGlobal->utilInspectFunction();

    if (!inspectFn || !inspectFn.isCallable()) {
        // Fallback to toString if util.inspect is not available
        JSC::JSValue value = JSC::JSValue::decode(valueEncoded);
        JSString* str = value.toString(globalObject);
        RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));
        return JSC::JSValue::encode(str);
    }

    // Create options object
    JSC::JSObject* options = JSC::constructEmptyObject(globalObject);
    options->putDirect(vm, JSC::Identifier::fromString(vm, "depth"_s), JSC::jsNumber(depth));
    options->putDirect(vm, JSC::Identifier::fromString(vm, "colors"_s), JSC::jsBoolean(colors));
    options->putDirect(vm, JSC::Identifier::fromString(vm, "maxArrayLength"_s), JSC::jsNumber(100));
    options->putDirect(vm, JSC::Identifier::fromString(vm, "maxStringLength"_s), JSC::jsNumber(10000));
    options->putDirect(vm, JSC::Identifier::fromString(vm, "breakLength"_s), JSC::jsNumber(80));

    JSC::MarkedArgumentBuffer args;
    args.append(JSC::JSValue::decode(valueEncoded));
    args.append(options);

    JSC::JSValue result = JSC::call(globalObject, inspectFn, JSC::ArgList(args), "util.inspect"_s);
    RETURN_IF_EXCEPTION(scope, JSC::JSValue::encode(JSC::jsUndefined()));

    return JSC::JSValue::encode(result);
}

extern "C" const JSC::EncodedJSValue* Bun__JSArray__getContiguousVector(
    JSC::EncodedJSValue encodedValue,
    uint32_t* outLength)
{
    JSC::JSValue value = JSC::JSValue::decode(encodedValue);
    if (!value.isCell())
        return nullptr;

    JSC::JSCell* cell = value.asCell();
    if (!JSC::isJSArray(cell))
        return nullptr;

    JSC::JSArray* array = uncheckedDowncast<JSC::JSArray>(cell);
    JSC::IndexingType indexing = array->indexingType();

    // Int32 and Contiguous shapes both store boxed EncodedJSValue in the
    // butterfly. Double / ArrayStorage / Undecided are excluded.
    if (!hasInt32(indexing) && !hasContiguous(indexing))
        return nullptr;

    if (!array->canDoFastIndexedAccess())
        return nullptr;

    JSC::Butterfly* butterfly = array->butterfly();
    uint32_t length = butterfly->publicLength();
    ASSERT(length <= butterfly->vectorLength());

    *outLength = length;
    return reinterpret_cast<const JSC::EncodedJSValue*>(butterfly->contiguous().data());
}

// Revalidates that the array's butterfly storage has not changed since
// getContiguousVector was called. Mirrors the check in JSC's fastArrayJoin
// (ArrayPrototypeInlines.h) which bails to the generic path when a
// side-effecting toString reallocated or transitioned the butterfly.
extern "C" bool Bun__JSArray__contiguousVectorIsStillValid(
    JSC::EncodedJSValue encodedValue,
    const JSC::EncodedJSValue* expected,
    uint32_t expectedLength)
{
    JSC::JSArray* array = uncheckedDowncast<JSC::JSArray>(JSC::JSValue::decode(encodedValue).asCell());
    JSC::IndexingType indexing = array->indexingType();
    if (!hasInt32(indexing) && !hasContiguous(indexing)) [[unlikely]]
        return false;
    if (!array->canDoFastIndexedAccess()) [[unlikely]]
        return false;
    JSC::Butterfly* butterfly = array->butterfly();
    if (butterfly->publicLength() != expectedLength) [[unlikely]]
        return false;
    return reinterpret_cast<const JSC::EncodedJSValue*>(butterfly->contiguous().data()) == expected;
}

extern "C" void JSC__ArrayBuffer__ref(JSC::ArrayBuffer* self) { self->ref(); }
extern "C" void JSC__ArrayBuffer__deref(JSC::ArrayBuffer* self) { self->deref(); }
extern "C" void JSC__ArrayBuffer__asBunArrayBuffer(JSC::ArrayBuffer* self, Bun__ArrayBuffer* out)
{
    const std::size_t byteLength = self->byteLength();
    out->ptr = static_cast<char*>(self->data());
    out->len = byteLength;
    out->byte_len = byteLength;
    out->_value = 0;
    out->cell_type = JSC::JSType::ArrayBufferType;
    out->shared = self->isShared();
    out->resizable = self->isResizableOrGrowableShared();
}

template<size_t bytes>
static inline __attribute__((always_inline)) SUPPRESS_ASAN void bun_zeroStack()
{
    volatile uintptr_t words[bytes / sizeof(uintptr_t)];
    for (auto& word : words)
        word = 0;
}

extern "C" NEVER_INLINE SUPPRESS_ASAN void Bun__zeroStackBelow()
{
    bun_zeroStack<3584>();
}

extern "C" void JSC__JSValue__forEachPropertyCallingOwnGetters(JSC::EncodedJSValue JSValue0, JSC::JSGlobalObject* globalObject, void* arg2, void (*iter)(JSC::JSGlobalObject* arg0, void* ctx, ZigString* arg2, JSC::EncodedJSValue JSValue3, bool isSymbol, bool isPrivateSymbol))
{
    JSC__JSValue__forEachPropertyImpl<false>(JSValue0, globalObject, arg2, iter, true);
}
