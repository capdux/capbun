import * as b from "../../../../bindgen-lib-aot.ts";

export const FSWatcher = b.class({
  rustPath: "crate::node::node_fs_watcher::FSWatcher",
  refCounted: true,
  finalize: true,
  thisValue: "js_this",
  internalFields: ["listener"],
  proto: {
    close: { capability: "js", rustName: "do_close" },
    ref: {},
    unref: {},
  },
});
