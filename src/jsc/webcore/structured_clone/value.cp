// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/value.rs | Eco: bun-only

//! Classification of JSC values and objects for structured cloning.

pub type DirectValue = i64;
pub type JsLocal = i64;
pub type JsString = *!?;
pub type JsBigInt = *!?;
pub type JsGetterSetter = *!?;
pub type JsFinalObject = *!?;
pub type JsCompiledObject = *!?;
pub type JsArray = *!?;
pub type JsMap = *!?;
pub type JsSet = *!?;
pub type JsArrayBuffer = *!?;
pub type JsArrayBufferView = *!?;
pub type JsRegExpObject = *!?;
pub type JsObject = *!?;
pub type JsErrorInstance = *!?;
pub type JsMessagePort = *!?;
pub type JsCryptoKey = *!?;
pub type JsWasmModule = *!?;
pub type JsWasmMemory = *!?;
pub type JsDomException = *!?;
pub type JsX509Certificate = *!?;
pub type JsKeyObject = *!?;

pub const JS_TYPE_STRING: u8 = 1;
pub const JS_TYPE_FINAL_OBJECT: u8 = 2;
pub const JS_TYPE_ARRAY: u8 = 3;
pub const JS_TYPE_SYMBOL: u8 = 4;
pub const JS_TYPE_CUSTOM_GETTER_SETTER: u8 = 5;
pub const JS_TYPE_GETTER_SETTER: u8 = 6;
pub const JS_TYPE_DERIVED_ARRAY: u8 = 7;
pub const JS_TYPE_HEAP_BIG_INT: u8 = 8;
pub const JS_TYPE_COMPILED_OBJECT: u8 = 9;
pub const JS_TYPE_MAP: u8 = 10;
pub const JS_TYPE_SET: u8 = 11;
pub const JS_TYPE_ARRAY_BUFFER: u8 = 12;
pub const JS_TYPE_REG_EXP_OBJECT: u8 = 13;

pub @c {
    fn SC__DirectValue__isEmpty(value: DirectValue): bool;
    fn SC__DirectValue__isImmediate(value: DirectValue): bool;
    fn SC__DirectValue__jsType(value: DirectValue): u8;
    fn SC__DirectValue__downcastString(value: DirectValue): JsString;
    fn SC__DirectValue__downcastBigInt(value: DirectValue): JsBigInt;
    fn SC__DirectValue__accessor(value: DirectValue): JsGetterSetter;
    fn SC__DirectValue__downcastFinalObject(value: DirectValue): JsFinalObject;
    fn SC__DirectValue__downcastCompiledObject(value: DirectValue): JsCompiledObject;
    fn SC__DirectValue__downcastArray(value: DirectValue): JsArray;
    fn SC__DirectValue__downcastMap(value: DirectValue): JsMap;
    fn SC__DirectValue__downcastSet(value: DirectValue): JsSet;
    fn SC__DirectValue__downcastBuffer(value: DirectValue): JsArrayBuffer;
    fn SC__DirectValue__downcastView(value: DirectValue): JsArrayBufferView;
    fn SC__DirectValue__downcastRegExp(value: DirectValue): JsRegExpObject;
    fn SC__DirectValue__downcastObject(value: DirectValue): JsObject;

    fn SC__JSObject__isDate(obj: JsObject): bool;
    fn SC__JSObject__getUnixTimestamp(obj: JsObject): f64;
    fn SC__JSObject__downcastError(obj: JsObject): JsErrorInstance;
    fn SC__JSObject__wrapperInternalValue(obj: JsObject, out_has_value: *bool!): JsLocal;
    fn SC__JsLocal__isSymbol(value: JsLocal): bool;
    fn SC__JSObject__asMessagePort(obj: JsObject): JsMessagePort;
    fn SC__JSObject__asDomException(obj: JsObject): JsDomException;
    fn SC__JSObject__downcastCryptoKey(obj: JsObject): JsCryptoKey;
    fn SC__JSObject__downcastKeyObject(obj: JsObject): JsKeyObject;
    fn SC__JSObject__downcastCertificate(obj: JsObject): JsX509Certificate;
    fn SC__JSObject__downcastWasmModule(obj: JsObject): JsWasmModule;
    fn SC__JSObject__downcastWasmMemory(obj: JsObject): JsWasmMemory;
}

pub union(enum) Kind {
    empty,
    /// A number, a boolean, `null` or `undefined`.
    immediate: JsLocal,
    js_string: JsString,
    big_int: JsBigInt,
    symbol,
    accessor: JsGetterSetter,
    custom_accessor,
    other_cell,
    final_object: JsFinalObject,
    compiled_object: JsCompiledObject,
    array: JsArray,
    map: JsMap,
    set: JsSet,
    buffer: JsArrayBuffer,
    view: JsArrayBufferView,
    reg_exp: JsRegExpObject,
    other_object: JsObject,

    static fn of(value: DirectValue): Kind {
        if (common := Kind.ifCommon(value)) {
            return common;
        }
        return Kind.ofUncommon(value);
    }

    /// As `of`, if that is quick to tell.
    static fn ifCommon(value: DirectValue): Kind? {
        if (unsafe { SC__DirectValue__isEmpty(value) }) {
            return Kind.empty;
        }
        if (unsafe { SC__DirectValue__isImmediate(value) }) {
            return Kind{ immediate: value };
        }
        const js_ty = unsafe { SC__DirectValue__jsType(value) };
        if (js_ty == JS_TYPE_STRING) {
            const s = unsafe { SC__DirectValue__downcastString(value) };
            if (s != null) return Kind{ js_string: s };
            return null;
        }
        if (js_ty == JS_TYPE_FINAL_OBJECT) {
            const o = unsafe { SC__DirectValue__downcastFinalObject(value) };
            if (o != null) return Kind{ final_object: o };
            return null;
        }
        if (js_ty == JS_TYPE_ARRAY) {
            const a = unsafe { SC__DirectValue__downcastArray(value) };
            if (a != null) return Kind{ array: a };
            return null;
        }
        return null;
    }

    static fn ofUncommon(value: DirectValue): Kind {
        const js_ty = unsafe { SC__DirectValue__jsType(value) };
        if (js_ty == JS_TYPE_SYMBOL) {
            return Kind.symbol;
        }
        if (js_ty == JS_TYPE_CUSTOM_GETTER_SETTER) {
            return Kind.custom_accessor;
        }
        if (js_ty == JS_TYPE_GETTER_SETTER) {
            const acc = unsafe { SC__DirectValue__accessor(value) };
            if (acc != null) return Kind{ accessor: acc };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_DERIVED_ARRAY) {
            const arr = unsafe { SC__DirectValue__downcastArray(value) };
            if (arr != null) return Kind{ array: arr };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_HEAP_BIG_INT) {
            const bi = unsafe { SC__DirectValue__downcastBigInt(value) };
            if (bi != null) return Kind{ big_int: bi };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_COMPILED_OBJECT) {
            const co = unsafe { SC__DirectValue__downcastCompiledObject(value) };
            if (co != null) return Kind{ compiled_object: co };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_MAP) {
            const m = unsafe { SC__DirectValue__downcastMap(value) };
            if (m != null) return Kind{ map: m };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_SET) {
            const s = unsafe { SC__DirectValue__downcastSet(value) };
            if (s != null) return Kind{ set: s };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_ARRAY_BUFFER) {
            const b = unsafe { SC__DirectValue__downcastBuffer(value) };
            if (b != null) return Kind{ buffer: b };
            return Kind.other_cell;
        }
        if (js_ty == JS_TYPE_REG_EXP_OBJECT) {
            const r = unsafe { SC__DirectValue__downcastRegExp(value) };
            if (r != null) return Kind{ reg_exp: r };
            return Kind.other_cell;
        }
        const v = unsafe { SC__DirectValue__downcastView(value) };
        if (v != null) return Kind{ view: v };
        const obj = unsafe { SC__DirectValue__downcastObject(value) };
        if (obj != null) return Kind{ other_object: obj };
        return Kind.other_cell;
    }
}

/// Of a `Kind.other_object`.
pub union(enum) Class {
    other,
    date: f64,
    /// A `Boolean`, `Number`, `String` or `BigInt` object, with this in it.
    boxed: JsLocal,
    error_instance: JsErrorInstance,
    port: JsMessagePort,
    crypto_key: JsCryptoKey,
    wasm_module: JsWasmModule,
    wasm_memory: JsWasmMemory,
    dom_exception: JsDomException,
    certificate: JsX509Certificate,
    key_object: JsKeyObject,

    static fn of(object: JsObject): Class {
        if (unsafe { SC__JSObject__isDate(object) }) {
            return Class{ date: unsafe { SC__JSObject__getUnixTimestamp(object) } };
        }
        const err_obj = unsafe { SC__JSObject__downcastError(object) };
        if (err_obj != null) {
            return Class{ error_instance: err_obj };
        }
        return Class.ofUncommon(object);
    }

    static fn ofUncommon(object: JsObject): Class {
        let has_boxed: bool = false;
        const inner = unsafe { SC__JSObject__wrapperInternalValue(object, &has_boxed) };
        if (has_boxed && !unsafe { SC__JsLocal__isSymbol(inner) }) {
            return Class{ boxed: inner };
        }
        const port = unsafe { SC__JSObject__asMessagePort(object) };
        if (port != null) return Class{ port: port };

        const dom_ex = unsafe { SC__JSObject__asDomException(object) };
        if (dom_ex != null) return Class{ dom_exception: dom_ex };

        const ckey = unsafe { SC__JSObject__downcastCryptoKey(object) };
        if (ckey != null) return Class{ crypto_key: ckey };

        const kobj = unsafe { SC__JSObject__downcastKeyObject(object) };
        if (kobj != null) return Class{ key_object: kobj };

        const cert = unsafe { SC__JSObject__downcastCertificate(object) };
        if (cert != null) return Class{ certificate: cert };

        const wmod = unsafe { SC__JSObject__downcastWasmModule(object) };
        if (wmod != null) return Class{ wasm_module: wmod };

        const wmem = unsafe { SC__JSObject__downcastWasmMemory(object) };
        if (wmem != null) return Class{ wasm_memory: wmem };

        return Class.other;
    }
}
