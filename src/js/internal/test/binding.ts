// Internal testing helper module: "internal/test/binding"
// Safe subset for pure-CP Bun 1.5 (without unported $bindgen / trace_events / dgram / dns native schemas).

const kHttp2Internals = Symbol.for("::bunhttp2internals::");

function internalBinding(name: string) {
  switch (name) {
    case "constants":
      return $processBindingConstants;
    case "quic":
      return require("internal/quic/binding");
    case "uv": {
      const uv = process.binding("uv");
      return {
        ...uv,
        getErrorMessage(err: number) {
          const entry = require("node:util").getSystemErrorMap().get(err);
          return entry ? entry[1] : `Unknown system error ${err}`;
        },
      };
    }
    case "credentials":
      return {
        safeGetenv(key: string) {
          return process.env[key];
        },
      };
    case "buffer": {
      const { constants } = require("node:buffer");
      return {
        kMaxLength: constants.MAX_LENGTH,
        kStringMaxLength: constants.MAX_STRING_LENGTH,
      };
    }
    case "http2": {
      const http2 = require("node:http2");
      return http2[kHttp2Internals] ?? {};
    }
    case "util":
      return {
        isInsideNodeModules: require("internal/shared").isInsideNodeModules,
      };
    default:
      throw new Error(`No such module: ${name}`);
  }
}

export default {
  internalBinding,
  primordials: {
    ArrayIsArray: Array.isArray,
    ArrayPrototypeFilter: Function.prototype.call.bind(Array.prototype.filter),
    ArrayPrototypeForEach: Function.prototype.call.bind(Array.prototype.forEach),
    ArrayPrototypeIncludes: Function.prototype.call.bind(Array.prototype.includes),
    ArrayPrototypeIndexOf: Function.prototype.call.bind(Array.prototype.indexOf),
    ArrayPrototypeJoin: Function.prototype.call.bind(Array.prototype.join),
    ArrayPrototypeMap: Function.prototype.call.bind(Array.prototype.map),
    ArrayPrototypePush: Function.prototype.call.bind(Array.prototype.push),
    ArrayPrototypeSlice: Function.prototype.call.bind(Array.prototype.slice),
    ErrorCaptureStackTrace: Error.captureStackTrace,
    FunctionPrototypeBind: Function.prototype.call.bind(Function.prototype.bind),
    FunctionPrototypeCall: Function.prototype.call.bind(Function.prototype.call),
    MathFloor: Math.floor,
    MathMax: Math.max,
    MathMin: Math.min,
    NumberIsFinite: Number.isFinite,
    NumberIsInteger: Number.isInteger,
    NumberIsNaN: Number.isNaN,
    NumberIsSafeInteger: Number.isSafeInteger,
    ObjectAssign: Object.assign,
    ObjectCreate: Object.create,
    ObjectDefineProperty: Object.defineProperty,
    ObjectEntries: Object.entries,
    ObjectFreeze: Object.freeze,
    ObjectGetOwnPropertyDescriptor: Object.getOwnPropertyDescriptor,
    ObjectGetOwnPropertyNames: Object.getOwnPropertyNames,
    ObjectGetPrototypeOf: Object.getPrototypeOf,
    ObjectHasOwn: Object.hasOwn,
    ObjectKeys: Object.keys,
    ObjectSetPrototypeOf: Object.setPrototypeOf,
    ObjectValues: Object.values,
    PromiseAll: Promise.all.bind(Promise),
    PromiseResolve: Promise.resolve.bind(Promise),
    ReflectApply: Reflect.apply,
    RegExpPrototypeExec: Function.prototype.call.bind(RegExp.prototype.exec),
    RegExpPrototypeTest: Function.prototype.call.bind(RegExp.prototype.test),
    SafeMap: Map,
    SafePromiseAll: Promise.all.bind(Promise),
    SafeSet: Set,
    StringPrototypeEndsWith: Function.prototype.call.bind(String.prototype.endsWith),
    StringPrototypeIncludes: Function.prototype.call.bind(String.prototype.includes),
    StringPrototypeReplace: Function.prototype.call.bind(String.prototype.replace),
    StringPrototypeSlice: Function.prototype.call.bind(String.prototype.slice),
    StringPrototypeSplit: Function.prototype.call.bind(String.prototype.split),
    StringPrototypeStartsWith: Function.prototype.call.bind(String.prototype.startsWith),
    StringPrototypeToLowerCase: Function.prototype.call.bind(String.prototype.toLowerCase),
    StringPrototypeTrim: Function.prototype.call.bind(String.prototype.trim),
    SymbolFor: Symbol.for,
  },
};
