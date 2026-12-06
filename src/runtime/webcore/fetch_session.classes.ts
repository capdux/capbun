import { define } from "../../codegen/class-definitions";

export default [
  define({
    name: "FetchSession",
    construct: true,
    constructNeedsThis: true,
    finalize: true,
    configurable: false,
    klass: {},
    JSType: "0b11101110",
    values: ["checkServerIdentity"],
    proto: {
      close: {
        fn: "close",
        length: 0,
      },
      "@@dispose": {
        fn: "close",
        length: 0,
      },
      fetch: {
        getter: "getFetch",
        this: true,
        cache: true,
      },
    },
  }),
];
