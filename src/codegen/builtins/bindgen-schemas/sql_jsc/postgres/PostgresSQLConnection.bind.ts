import * as b from "../../../../bindgen-lib-aot.ts";

export const PostgresSQLConnection = b.class({
  rustPath: "crate::postgres::PostgresSQLConnection",
  refCounted: true,
  finalize: true,
  thisValue: "js_value",
  internalFields: ["onconnect", "onclose", "onretire", "checkServerIdentity", "columnTransform", "onnotification"],
  proto: {
    close: { capability: "js", rustName: "do_close" },
    flush: {},
    hold: {},
    inTransaction: { getter: b.bool },
    onnotification: { setter: true, internalField: "onnotification" },
    ref: {},
    sasl: { getter: b.bool },
    unhold: { capability: "js" },
  },
});
