import * as b from "../../../../bindgen-lib-aot.ts";

export const HTMLBundle = b.class({
  rustPath: "crate::server::html_bundle::HTMLBundle",
  refCounted: true,
  proto: {
    index: { getter: b.string.utf8, cache: true },
  },
});
