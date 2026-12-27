import * as b from "../../../bindgen-lib-aot.ts";

export const _stat = b.fn({
  args: {
    str: b.string.loose.utf8,
  },
  returns: b.i32,
  rustPath: "crate::node_module_module::stat",
});
