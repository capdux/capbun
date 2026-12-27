import * as b from "../../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::napi::napi_body" });

export const threadsafeFunctionLiveCount = b.fn({ returns: b.usize });
