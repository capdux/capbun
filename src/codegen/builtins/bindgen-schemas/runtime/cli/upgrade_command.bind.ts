import * as b from "../../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::cli::upgrade_command::upgrade_js_bindings" });

export const upgradeTestHelpers = b.namespace({
  openTempDirWithoutSharingDelete: { length: 1 },
  closeTempDirHandle: { length: 1 },
});
