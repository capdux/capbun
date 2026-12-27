import * as b from "../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::resolver_jsc" });

export const _nodeModulePaths = b.fn({ args: { path: b.string.allowStringObject }, returns: b.array(b.string) });
