// src/runtime/crypto/boringssl_jsc.cp
//! JSC bridge for BoringSSL error formatting. Keeps `src/boringssl/` free of JSC types.
import bun from "bun";
const jsc = bun.jsc;
const boring = bun.BoringSSL.c;

pub fn ERR_toJS(globalThis: *jsc.JSGlobalObject, err_code: u32): jsc.JSValue {
    const prefix = "BoringSSL ";
    let outbuf: [139]u8 = undefined;
    @memset(&outbuf, 0);
    @memcpy(outbuf[0..prefix.len], prefix);
    const message_buf = outbuf[prefix.len..];

    boring.ERR_error_string_n(err_code, message_buf, message_buf.len);

    const error_message: string = bun.sliceTo(outbuf[0..], 0);
    const is_bad_decrypt = (boring.ERR_GET_LIB(err_code) == boring.ERR_LIB_PEM && boring.ERR_GET_REASON(err_code) == boring.PEM_R_BAD_PASSWORD_READ) || (boring.ERR_GET_LIB(err_code) == boring.ERR_LIB_CIPHER && boring.ERR_GET_REASON(err_code) == boring.CIPHER_R_BAD_DECRYPT);
    if (error_message.len == prefix.len) {
        if (is_bad_decrypt) return globalThis.ERR(.OSSL_BAD_DECRYPT, "bad decrypt", .{}).toJS();
        return globalThis.ERR(.BORINGSSL, "An unknown BoringSSL error occurred: {d}", .{err_code}).toJS();
    }
    if (is_bad_decrypt) return globalThis.ERR(.OSSL_BAD_DECRYPT, "{s}", .{error_message}).toJS();
    return globalThis.ERR(.BORINGSSL, "{s}", .{error_message}).toJS();
}
