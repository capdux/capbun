import * as b from "../../../../bindgen-lib-aot.ts";

export const getDeinitCountForTesting = b.fn({
  returns: b.usize,
  rustPath: "crate::bake::get_deinit_count_for_testing",
});
