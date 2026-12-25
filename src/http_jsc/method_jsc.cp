// Source: bun-v1.5.0 src/http_jsc/method_jsc.rs | Eco: bun-only
import { Method } from "../http_types/Method.zig";
import bun from "bun";
const jsc = bun.jsc;

@c fn Bun__HTTPMethod__toJS(method: Method, globalObject: *jsc.JSGlobalObject): jsc.JSValue;

pub const toJS = Bun__HTTPMethod__toJS;

pub fn isForbidden(method: []const u8): bool {
    return bun.strings.eqlCaseInsensitiveASCII(method, "CONNECT", true) || bun.strings.eqlCaseInsensitiveASCII(method, "TRACE", true) || bun.strings.eqlCaseInsensitiveASCII(method, "TRACK", true);
}
