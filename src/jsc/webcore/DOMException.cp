// Source: bun-v1.5.0 src/jsc/webcore/DOMException.rs | Eco: bun-only

//! https://webidl.spec.whatwg.org/#idl-DOMException

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = *!?;
pub type JsString = *!?;
pub type JsObject = *!?;
pub type JsStructure = *!?;
pub type JsNewTarget = *!?;
pub type JsWrapper = *!?;
pub type JsError = *!?;

/// WebIDL legacy `DOMException` numeric error codes (`1..=25`).
pub const INDEX_SIZE_ERR: u16 = 1;
pub const DOMSTRING_SIZE_ERR: u16 = 2;
pub const HIERARCHY_REQUEST_ERR: u16 = 3;
pub const WRONG_DOCUMENT_ERR: u16 = 4;
pub const INVALID_CHARACTER_ERR: u16 = 5;
pub const NO_DATA_ALLOWED_ERR: u16 = 6;
pub const NO_MODIFICATION_ALLOWED_ERR: u16 = 7;
pub const NOT_FOUND_ERR: u16 = 8;
pub const NOT_SUPPORTED_ERR: u16 = 9;
pub const INUSE_ATTRIBUTE_ERR: u16 = 10;
pub const INVALID_STATE_ERR: u16 = 11;
pub const SYNTAX_ERR: u16 = 12;
pub const INVALID_MODIFICATION_ERR: u16 = 13;
pub const NAMESPACE_ERR: u16 = 14;
pub const INVALID_ACCESS_ERR: u16 = 15;
pub const VALIDATION_ERR: u16 = 16;
pub const TYPE_MISMATCH_ERR: u16 = 17;
pub const SECURITY_ERR: u16 = 18;
pub const NETWORK_ERR: u16 = 19;
pub const ABORT_ERR: u16 = 20;
pub const URL_MISMATCH_ERR: u16 = 21;
pub const QUOTA_EXCEEDED_ERR: u16 = 22;
pub const TIMEOUT_ERR: u16 = 23;
pub const INVALID_NODE_TYPE_ERR: u16 = 24;
pub const DATA_CLONE_ERR: u16 = 25;

pub struct Description {
    name: []const u8,
    message: []const u8,
    legacy_code: u8,
}

/// The name, the message and the legacy code, in the order of `DOMExceptionCode`.
pub const DESCRIPTIONS: [32]Description = [
    Description{ name: "IndexSizeError", message: "The index is not in the allowed range.", legacy_code: 1 },
    Description{ name: "HierarchyRequestError", message: "The operation would yield an incorrect node tree.", legacy_code: 3 },
    Description{ name: "WrongDocumentError", message: "The object is in the wrong document.", legacy_code: 4 },
    Description{ name: "InvalidCharacterError", message: "The string contains invalid characters.", legacy_code: 5 },
    Description{ name: "NoModificationAllowedError", message: "The object can not be modified.", legacy_code: 7 },
    Description{ name: "NotFoundError", message: "The object can not be found here.", legacy_code: 8 },
    Description{ name: "NotSupportedError", message: "The operation is not supported.", legacy_code: 9 },
    Description{ name: "InUseAttributeError", message: "The attribute is in use.", legacy_code: 10 },
    Description{ name: "InvalidStateError", message: "The object is in an invalid state.", legacy_code: 11 },
    Description{ name: "SyntaxError", message: "The string did not match the expected pattern.", legacy_code: 12 },
    Description{ name: "InvalidModificationError", message: " The object can not be modified in this way.", legacy_code: 13 },
    Description{ name: "NamespaceError", message: "The operation is not allowed by Namespaces in XML.", legacy_code: 14 },
    Description{ name: "InvalidAccessError", message: "The object does not support the operation or argument.", legacy_code: 15 },
    Description{ name: "TypeMismatchError", message: "The type of an object was incompatible with the expected type of the parameter associated to the object.", legacy_code: 17 },
    Description{ name: "SecurityError", message: "The operation is insecure.", legacy_code: 18 },
    Description{ name: "NetworkError", message: " A network error occurred.", legacy_code: 19 },
    Description{ name: "AbortError", message: "The operation was aborted.", legacy_code: 20 },
    Description{ name: "URLMismatchError", message: "The given URL does not match another URL.", legacy_code: 21 },
    Description{ name: "QuotaExceededError", message: "The quota has been exceeded.", legacy_code: 22 },
    Description{ name: "TimeoutError", message: "The operation timed out.", legacy_code: 23 },
    Description{ name: "InvalidNodeTypeError", message: "The supplied node is incorrect or has an incorrect ancestor for this operation.", legacy_code: 24 },
    Description{ name: "DataCloneError", message: "The object can not be cloned.", legacy_code: 25 },
    Description{ name: "EncodingError", message: "The encoding operation (either encoded or decoding) failed.", legacy_code: 0 },
    Description{ name: "NotReadableError", message: "The I/O read operation failed.", legacy_code: 0 },
    Description{ name: "UnknownError", message: "The operation failed for an unknown transient reason (e.g. out of memory).", legacy_code: 0 },
    Description{ name: "ConstraintError", message: "A mutation operation in a transaction failed because a constraint was not satisfied.", legacy_code: 0 },
    Description{ name: "DataError", message: "Provided data is inadequate.", legacy_code: 0 },
    Description{ name: "TransactionInactiveError", message: "A request was placed against a transaction which is currently not active, or which is finished.", legacy_code: 0 },
    Description{ name: "ReadOnlyError", message: "The mutating operation was attempted in a \"readonly\" transaction.", legacy_code: 0 },
    Description{ name: "VersionError", message: "An attempt was made to open a database using a lower version than the existing version.", legacy_code: 0 },
    Description{ name: "OperationError", message: "The operation failed for an operation-specific reason.", legacy_code: 0 },
    Description{ name: "NotAllowedError", message: "The request is not allowed by the user agent or the platform in the current context, possibly because the user denied permission.", legacy_code: 0 },
];

pub @c {
    fn js_DOMException__message(wrapper: JsWrapper, heap: JsHeap): JsString;
    fn js_DOMException__set_message(wrapper: JsWrapper, heap: JsHeap, message: JsString);
    fn js_DOMException__name(wrapper: JsWrapper, heap: JsHeap): JsString;
    fn js_DOMException__set_name(wrapper: JsWrapper, heap: JsHeap, name: JsString);
    fn js_DOMException__into_js(heap: JsHeap, legacy_code: u8): JsWrapper;
    fn js_DOMException__create_with_structure(
        structure: JsStructure,
        heap: JsHeap,
        legacy_code: u8,
    ): JsWrapper;
    fn js_DOMException__as_value(wrapper: JsWrapper): JsLocal;
    fn js_DOMException__add_error_info(wrapper: JsWrapper, heap: JsHeap);
    fn js_DOMException__define_cause_non_enumerable(
        wrapper: JsWrapper,
        heap: JsHeap,
        cause: JsLocal,
    );

    fn js_JsHeap__empty_string(heap: JsHeap): JsString;
    fn js_JsHeap__create_latin1_string(heap: JsHeap, ptr: [*]const u8!, len: usize): JsString;
    fn js_JsHeap__try_create_utf8_string(heap: JsHeap, ptr: [*]const u8!, len: usize): JsString;
    fn js_JsHeap__has_pending_termination(heap: JsHeap): bool;
    fn js_JsScope__heap(cx: JsScope): JsHeap;

    fn js_JSString__eq_ascii(str: JsString, heap: JsHeap, ptr: [*]const u8!, len: usize): bool;
    fn js_JSString__is_empty(str: JsString): bool;

    fn js_JsLocal__undefined(): JsLocal;
    fn js_JsLocal__is_undefined(value: JsLocal): bool;
    fn js_JsLocal__downcast_object(value: JsLocal): JsObject;
    fn js_JsLocal__to_string(value: JsLocal, cx: JsScope): JsString;

    fn js_JSObject__get_name(obj: JsObject, cx: JsScope, out_ok: *bool!): JsLocal;
    fn js_JSObject__get_cause_if_exists(
        obj: JsObject,
        cx: JsScope,
        out_has_cause: *bool!,
        out_ok: *bool!,
    ): JsLocal;
    fn js_JsNewTarget__structure(new_target: JsNewTarget, cx: JsScope): JsStructure;
    fn js_Error__from_value(value: JsLocal): JsError;
}

pub struct DOMException {
    legacy_code: u8 = 0,

    static fn named(heap: JsHeap, name_arg: JsString): DOMException {
        let i: usize = 0;
        while (i < DESCRIPTIONS.len) : (i += 1) {
            const desc = DESCRIPTIONS[i];
            const eq = unsafe {
                js_JSString__eq_ascii(name_arg, heap, desc.name.ptr, desc.name.len)
            };
            if (eq) {
                return DOMException{ legacy_code: desc.legacy_code };
            }
        }
        return DOMException{ legacy_code: 0 };
    }

    static fn describe(
        wrapper: JsWrapper,
        heap: JsHeap,
        msg_arg: JsString,
        name_arg: JsString,
    ): JsWrapper {
        unsafe {
            js_DOMException__set_message(wrapper, heap, msg_arg);
            js_DOMException__set_name(wrapper, heap, name_arg);
        }
        return wrapper;
    }

    /// `new DOMException(message, name)`. Neither is a rope.
    static fn create(heap: JsHeap, msg_arg: JsString, name_arg: JsString): JsWrapper {
        const exc = DOMException.named(heap, name_arg);
        const wrapper = unsafe { js_DOMException__into_js(heap, exc.legacy_code) };
        return DOMException.describe(wrapper, heap, msg_arg, name_arg);
    }

    /// One that native code throws, which has a `stack`. An empty `message` is the usual one.
    static fn createWithCode(heap: JsHeap, code: u8, msg_arg: JsString): JsWrapper {
        const idx: usize = code;
        let name_bytes: []const u8 = "";
        let usual_message: []const u8 = "";
        let legacy_code: u8 = 0;
        if (idx < DESCRIPTIONS.len) {
            const desc = DESCRIPTIONS[idx];
            name_bytes = desc.name;
            usual_message = desc.message;
            legacy_code = desc.legacy_code;
        }
        const final_message = if (unsafe { js_JSString__is_empty(msg_arg) })
            unsafe { js_JsHeap__create_latin1_string(heap, usual_message.ptr, usual_message.len) }
        else
            msg_arg;
        const name_str = unsafe {
            js_JsHeap__create_latin1_string(heap, name_bytes.ptr, name_bytes.len)
        };
        const wrapper = unsafe { js_DOMException__into_js(heap, legacy_code) };
        * = DOMException.describe(wrapper, heap, final_message, name_str);
        unsafe { js_DOMException__add_error_info(wrapper, heap); }
        return wrapper;
    }

    static fn message(wrapper: JsWrapper, heap: JsHeap): JsString {
        const msg = unsafe { js_DOMException__message(wrapper, heap) };
        if (msg != null) return msg;
        return unsafe { js_JsHeap__empty_string(heap) };
    }

    static fn name(wrapper: JsWrapper, heap: JsHeap): JsString {
        const nm = unsafe { js_DOMException__name(wrapper, heap) };
        if (nm != null) return nm;
        return unsafe { js_JsHeap__empty_string(heap) };
    }

    static fn constructor(
        cx: JsScope,
        new_target: JsNewTarget,
        msg_arg: JsString?,
        options: JsLocal,
    ): JsWrapper? {
        const object = unsafe { js_JsLocal__downcast_object(options) };
        let name_val: JsLocal = options;
        if (object != null) {
            let ok: bool = false;
            name_val = unsafe { js_JSObject__get_name(object, cx, &ok) };
            if (!ok) return null;
        }

        const heap = unsafe { js_JsScope__heap(cx) };
        let name_str: JsString = null;
        if (unsafe { js_JsLocal__is_undefined(name_val) }) {
            const err_lit: []const u8 = "Error";
            name_str = unsafe {
                js_JsHeap__create_latin1_string(heap, err_lit.ptr, err_lit.len)
            };
        } else {
            name_str = unsafe { js_JsLocal__to_string(name_val, cx) };
            if (name_str == null) return null;
        }

        let has_cause: bool = false;
        let cause_val: JsLocal = null;
        if (object != null) {
            let ok: bool = false;
            cause_val = unsafe {
                js_JSObject__get_cause_if_exists(object, cx, &has_cause, &ok)
            };
            if (!ok) return null;
        }

        const structure = unsafe { js_JsNewTarget__structure(new_target, cx) };
        if (structure == null) return null;

        const exc = DOMException.named(heap, name_str);
        const wrapper = unsafe {
            js_DOMException__create_with_structure(structure, heap, exc.legacy_code)
        };
        let msg_str: JsString = null;
        if (m := msg_arg) {
            msg_str = m;
        } else {
            msg_str = unsafe { js_JsHeap__empty_string(heap) };
        }
        * = DOMException.describe(wrapper, heap, msg_str, name_str);
        if (has_cause) {
            unsafe { js_DOMException__define_cause_non_enumerable(wrapper, heap, cause_val); }
        }
        return wrapper;
    }

    fn getCode(): u16 {
        return _.legacy_code;
    }
}

/// `undefined` while the script is being terminated. An empty message is the usual one.
pub fn createDomException(heap: JsHeap, code: u8, text: []const u8): JsLocal {
    if (unsafe { js_JsHeap__has_pending_termination(heap) }) {
        return unsafe { js_JsLocal__undefined() };
    }
    const created = unsafe { js_JsHeap__try_create_utf8_string(heap, text.ptr, text.len) };
    const message = if (created != null) created else unsafe { js_JsHeap__empty_string(heap) };
    const exception = DOMException.createWithCode(heap, code, message);
    return unsafe { js_DOMException__as_value(exception) };
}

/// Constructs a JS `Error` wrapping a `DOMException`.
pub fn domException(heap: JsHeap, code: u8, text: []const u8): JsError {
    const val = createDomException(heap, code, text);
    return unsafe { js_Error__from_value(val) };
}
