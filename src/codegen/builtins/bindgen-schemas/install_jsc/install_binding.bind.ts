import * as b from "../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::install_binding" });

export const installTestHelpers = b.namespace({
  parseLockfile: {
    args: { cwd: b.string.loose.utf8 },
    returns: b.any,
    capability: "js",
    throws: true,
  },
});
