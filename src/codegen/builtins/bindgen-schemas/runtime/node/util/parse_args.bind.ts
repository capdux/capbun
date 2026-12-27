import * as b from "../../../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::node::util::parse_args" });

export const parseArgs = b.fn({ args: { config: b.any }, returns: b.any, capability: "js", throws: true });
