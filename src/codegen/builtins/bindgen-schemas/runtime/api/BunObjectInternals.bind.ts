import * as b from "../../../../bindgen-lib-aot.ts";

export default b.module({ rustPath: "crate::api::bun_object" });

/** Called by the entry point the bundler generates for a macro. */
export const registerMacro = b.fn({
  args: { id: b.f64, callback: b.any },
  capability: "heap",
  throws: true,
});
