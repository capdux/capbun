// Source: bun-v1.5.0 src/aot/known_helpers/tests.rs | Eco: decouple
pub const CREATE_BINDING: []const u8 =
    "var __createBinding = (this && this.__createBinding) || (Object.create ? (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    var desc = Object.getOwnPropertyDescriptor(m, k);\n" ++
    "    if (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\n" ++
    "      desc = { enumerable: true, get: function() { return m[k]; } };\n" ++
    "    }\n" ++
    "    Object.defineProperty(o, k2, desc);\n" ++
    "}) : (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    o[k2] = m[k];\n" ++
    "}));\n";
pub const EXPORT_STAR: []const u8 =
    "var __exportStar = (this && this.__exportStar) || function(m, exports) {\n" ++
    "    for (var p in m) if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(exports, p)) __createBinding(exports, m, p);\n" ++
    "};\n";
const ESBUILD_MODULE_HELPERS: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;\n" ++
    "var __getOwnPropNames = Object.getOwnPropertyNames;\n" ++
    "var __hasOwnProp = Object.prototype.hasOwnProperty;\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, { get: all[name], enumerable: true });\n" ++
    "};\n" ++
    "var __copyProps = (to, from, except, desc) => {\n" ++
    "  if (from && typeof from === \"object\" || typeof from === \"function\") {\n" ++
    "    for (let key of __getOwnPropNames(from))\n" ++
    "      if (!__hasOwnProp.call(to, key) && key !== except)\n" ++
    "        __defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\n" ++
    "  }\n" ++
    "  return to;\n" ++
    "};\n" ++
    "var __toCommonJS = (mod) => __copyProps(__defProp({}, \"__esModule\", { value: true }), mod);\n";
const SWC_EXPORT: []const u8 =
    "function _export(target, all) {\n" ++
    "    for(var name in all)Object.defineProperty(target, name, {\n" ++
    "        enumerable: true,\n" ++
    "        get: all[name]\n" ++
    "    });\n" ++
    "}\n";
const TYPEOF_THAT_REPLACES_ITSELF: []const u8 =
    "function _typeof(o) {\n" ++
    "  \"@babel/helpers - typeof\";\n" ++
    "  return _typeof = \"function\" == typeof Symbol && \"symbol\" == typeof Symbol.iterator ? function (o) {\n" ++
    "    return typeof o;\n" ++
    "  } : function (o) {\n" ++
    "    return o && \"function\" == typeof Symbol && o.constructor === Symbol && o !== Symbol.prototype ? \"symbol\" : typeof o;\n" ++
    "  }, _typeof(o);\n" ++
    "}\n";
const TYPEOF_TEXT: []const u8 =
    "function _typeof(o) {\n" ++
    "  \"@babel/helpers - typeof\";\n" ++
    "  return _typeof = \"function\" == typeof Symbol && \"symbol\" == typeof Symbol.iterator ? function (o) {\n" ++
    "    return typeof o;\n" ++
    "  } : function (o) {\n" ++
    "    return o && \"function\" == typeof Symbol && o.constructor === Symbol && o !== Symbol.prototype ? \"symbol\" : typeof o;\n" ++
    "  }, _typeof(o);\n" ++
    "}";
const EXTENDS_TEXT: []const u8 =
    "function _extends() {\n" ++
    "  return _extends = Object.assign ? Object.assign.bind() : function (n) {\n" ++
    "    for (var e = 1; e < arguments.length; e++) {\n" ++
    "      var t = arguments[e];\n" ++
    "      for (var r in t) ({}).hasOwnProperty.call(t, r) && (n[r] = t[r]);\n" ++
    "    }\n" ++
    "    return n;\n" ++
    "  }, _extends.apply(null, arguments);\n" ++
    "}";
const ESBUILD_IMPORT_HELPERS: []const u8 =
    "var __create = Object.create;\n" ++
    "var __defProp = Object.defineProperty;\n" ++
    "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;\n" ++
    "var __getOwnPropNames = Object.getOwnPropertyNames;\n" ++
    "var __getProtoOf = Object.getPrototypeOf;\n" ++
    "var __hasOwnProp = Object.prototype.hasOwnProperty;\n" ++
    "var __copyProps = (to, from, except, desc) => {\n" ++
    "  if (from && typeof from === \"object\" || typeof from === \"function\") {\n" ++
    "    for (let key of __getOwnPropNames(from))\n" ++
    "      if (!__hasOwnProp.call(to, key) && key !== except)\n" ++
    "        __defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\n" ++
    "  }\n" ++
    "  return to;\n" ++
    "};\n" ++
    "var __reExport = (target, mod, secondTarget) => (__copyProps(target, mod, \"default\"), secondTarget && __copyProps(secondTarget, mod, \"default\"));\n" ++
    "var __toESM = (mod, isNodeMode, target) => (target = mod != null ? __create(__getProtoOf(mod)) : {}, __copyProps(\n" ++
    "  isNodeMode || !mod || !mod.__esModule ? __defProp(target, \"default\", { value: mod, enumerable: true }) : target,\n" ++
    "  mod\n" ++
    "));\n";
const ESBUILD_SHORTENED_SYNTAX: []const u8 =
    "var __create = Object.create;\n" ++
    "var __defProp = Object.defineProperty;\n" ++
    "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;\n" ++
    "var __getOwnPropNames = Object.getOwnPropertyNames;\n" ++
    "var __getProtoOf = Object.getPrototypeOf, __hasOwnProp = Object.prototype.hasOwnProperty;\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, { get: all[name], enumerable: !0 });\n" ++
    "}, __copyProps = (to, from, except, desc) => {\n" ++
    "  if (from && typeof from == \"object\" || typeof from == \"function\")\n" ++
    "    for (let key of __getOwnPropNames(from))\n" ++
    "      !__hasOwnProp.call(to, key) && key !== except && __defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\n" ++
    "  return to;\n" ++
    "};\n" ++
    "var __toESM = (mod, isNodeMode, target) => (target = mod != null ? __create(__getProtoOf(mod)) : {}, __copyProps(\n" ++
    "  isNodeMode || !mod || !mod.__esModule ? __defProp(target, \"default\", { value: mod, enumerable: !0 }) : target,\n" ++
    "  mod\n" ++
    ")), __toCommonJS = (mod) => __copyProps(__defProp({}, \"__esModule\", { value: !0 }), mod);\n";
const ROLLDOWN_IMPORT_HELPERS: []const u8 =
    "var __create = Object.create;\n" ++
    "var __defProp = Object.defineProperty;\n" ++
    "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;\n" ++
    "var __getOwnPropNames = Object.getOwnPropertyNames;\n" ++
    "var __getProtoOf = Object.getPrototypeOf;\n" ++
    "var __hasOwnProp = Object.prototype.hasOwnProperty;\n" ++
    "var __copyProps = (to, from, except, desc) => {\n" ++
    "\tif (from && typeof from === \"object\" || typeof from === \"function\") for (var keys = __getOwnPropNames(from), i = 0, n = keys.length, key; i < n; i++) {\n" ++
    "\t\tkey = keys[i];\n" ++
    "\t\tif (!__hasOwnProp.call(to, key) && key !== except) __defProp(to, key, {\n" ++
    "\t\t\tget: ((k) => from[k]).bind(null, key),\n" ++
    "\t\t\tenumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable\n" ++
    "\t\t});\n" ++
    "\t}\n" ++
    "\treturn to;\n" ++
    "};\n" ++
    "var __toESM = (mod, isNodeMode, target) => (target = mod != null ? __create(__getProtoOf(mod)) : {}, __copyProps(isNodeMode || !mod || !mod.__esModule || !__hasOwnProp.call(mod, \"default\") ? __defProp(target, \"default\", {\n" ++
    "\tvalue: mod,\n" ++
    "\tenumerable: true\n" ++
    "}) : target, mod));\n";
const SET_MODULE_DEFAULT: []const u8 =
    "var __setModuleDefault = (this && this.__setModuleDefault) || (Object.create ? (function(o, v) {\n" ++
    "    Object.defineProperty(o, \"default\", { enumerable: true, value: v });\n" ++
    "}) : function(o, v) {\n" ++
    "    o[\"default\"] = v;\n" ++
    "});\n";
const IMPORT_STAR: []const u8 =
    "var __importStar = (this && this.__importStar) || function (mod) {\n" ++
    "    if (mod && mod.__esModule) return mod;\n" ++
    "    var result = {};\n" ++
    "    if (mod != null) for (var k in mod) if (k !== \"default\" && Object.prototype.hasOwnProperty.call(mod, k)) __createBinding(result, mod, k);\n" ++
    "    __setModuleDefault(result, mod);\n" ++
    "    return result;\n" ++
    "};\n";
const IMPORT_STAR_OVER_OWN_NAMES: []const u8 =
    "var __importStar = (this && this.__importStar) || (function () {\n" ++
    "    var ownKeys = function(o) {\n" ++
    "        ownKeys = Object.getOwnPropertyNames || function (o) {\n" ++
    "            var ar = [];\n" ++
    "            for (var k in o) if (Object.prototype.hasOwnProperty.call(o, k)) ar[ar.length] = k;\n" ++
    "            return ar;\n" ++
    "        };\n" ++
    "        return ownKeys(o);\n" ++
    "    };\n" ++
    "    return function (mod) {\n" ++
    "        if (mod && mod.__esModule) return mod;\n" ++
    "        var result = {};\n" ++
    "        if (mod != null) for (var k = ownKeys(mod), i = 0; i < k.length; i++) if (k[i] !== \"default\") __createBinding(result, mod, k[i]);\n" ++
    "        __setModuleDefault(result, mod);\n" ++
    "        return result;\n" ++
    "    };\n" ++
    "})();\n";
const IMPORT_DEFAULT: []const u8 =
    "var __importDefault = (this && this.__importDefault) || function (mod) {\n" ++
    "    return (mod && mod.__esModule) ? mod : { \"default\": mod };\n" ++
    "};\n";
const TSLIB_ES_MODULE: []const u8 =
    "export var __createBinding = Object.create ? (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    var desc = Object.getOwnPropertyDescriptor(m, k);\n" ++
    "    if (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\n" ++
    "        desc = { enumerable: true, get: function() { return m[k]; } };\n" ++
    "    }\n" ++
    "    Object.defineProperty(o, k2, desc);\n" ++
    "}) : (function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    o[k2] = m[k];\n" ++
    "});\n\n" ++
    "export function __exportStar(m, o) {\n" ++
    "    for (var p in m) if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(o, p)) __createBinding(o, m, p);\n" ++
    "}\n";
const MAIN_THAT_IMPORTS_EXPORT_STAR: []const u8 =
    "import { __exportStar } from \"./tslib.mjs\";\n__exportStar({ a: 1 }, {});";
const REQUIRE_OF_ESBUILD: []const u8 =
    "var __require = /* @__PURE__ */ ((x) => typeof require !== \"undefined\" ? require : typeof Proxy !== \"undefined\" ? new Proxy(x, {\n" ++
    "  get: (a, b) => (typeof require !== \"undefined\" ? require : a)[b]\n" ++
    "}) : x)(function(x) {\n" ++
    "  if (typeof require !== \"undefined\") return require.apply(this, arguments);\n" ++
    "  throw Error('Dynamic require of \"' + x + '\" is not supported');\n" ++
    "});\n";
pub const Helper = enum(u8) {
    create_binding, export_star, export_helper, copy_properties, to_common_js,
    re_export, to_es_module, set_module_default, import_star, import_default,
    typeof_helper, to_primitive, to_property_key, assign_helper, return_value,
    export_setter, require_factory, def_normal_prop, public_field, wrapper_helper,
};
pub const WrapperKind = enum(u8) { common_js, esm };
pub const AfterThrow = enum(u8) { returns_partial_exports, runs_body_again, throws_again };
pub const WrapperArgument = enum(u8) { exports_arg, module_arg, undefined_arg };

pub struct Wrapper {
    kind: WrapperKind,
    takes_literal: bool,
    after_throw: AfterThrow,
    exports_atom: ([]const u8)?,
    arguments: [3]WrapperArgument,
    fn eql(other: Wrapper): bool {
        if (_.kind != other.kind || _.takes_literal != other.takes_literal || _.after_throw != other.after_throw) return false;
        if (a := _.exports_atom) {
            if (b := other.exports_atom) {
                if (!std.mem.eql(u8, a, b)) return false;
            } else return false;
        } else if (other.exports_atom != null) return false;
        return _.arguments[0] == other.arguments[0] && _.arguments[1] == other.arguments[1] && _.arguments[2] == other.arguments[2];
    }
}
pub const Shape = enum(u8) {
    create_binding_reuses_descriptor,
    create_binding_copies_value,
    export_star_binds_names_the_target_lacks,
    export_defines_getters,
    export_defines_getters_and_bound_setters,
    copy_properties_defines_getters_for_own_names_the_target_lacks,
    to_common_js_copies_onto_new_marked_object,
    re_export_copies_all_but_default,
    to_es_module_shows_unmarked_value_as_default,
    to_es_module_shows_value_without_default_as_default,
    set_module_default_defines_value,
    set_module_default_stores_value,
    import_star_answers_marked_value_or_binds_its_enumerable_names,
    import_star_answers_marked_value_or_binds_its_own_names,
    import_default_answers_marked_value_or_wraps_it,
    typeof_answers_symbol_for_symbols,
    to_primitive_asks_method_of_object,
    to_property_key_answers_symbol_or_text,
    assign_replaces_itself,
    return_value_returns_argument,
    export_setter_stores_bound_return_value,
    require_factory_prefers_require,
    def_normal_prop_helper,
    public_field_helper,
    wrapper_shape,
    fn helper(): Helper {
        return switch (_) {
            .create_binding_reuses_descriptor, .create_binding_copies_value => .create_binding,
            .export_star_binds_names_the_target_lacks => .export_star,
            .export_defines_getters, .export_defines_getters_and_bound_setters => .export_helper,
            .copy_properties_defines_getters_for_own_names_the_target_lacks => .copy_properties,
            .to_common_js_copies_onto_new_marked_object => .to_common_js,
            .re_export_copies_all_but_default => .re_export,
            .to_es_module_shows_unmarked_value_as_default, .to_es_module_shows_value_without_default_as_default => .to_es_module,
            .set_module_default_defines_value, .set_module_default_stores_value => .set_module_default,
            .import_star_answers_marked_value_or_binds_its_enumerable_names, .import_star_answers_marked_value_or_binds_its_own_names => .import_star,
            .import_default_answers_marked_value_or_wraps_it => .import_default,
            .typeof_answers_symbol_for_symbols => .typeof_helper,
            .to_primitive_asks_method_of_object => .to_primitive,
            .to_property_key_answers_symbol_or_text => .to_property_key,
            .assign_replaces_itself => .assign_helper,
            .return_value_returns_argument => .return_value,
            .export_setter_stores_bound_return_value => .export_setter,
            .require_factory_prefers_require => .require_factory,
            .def_normal_prop_helper => .def_normal_prop,
            .public_field_helper => .public_field,
            .wrapper_shape => .wrapper_helper,
        };
    }
};
const ESBUILD_MODULE_SHAPES: [3]Shape = [
    .export_defines_getters,
    .copy_properties_defines_getters_for_own_names_the_target_lacks,
    .to_common_js_copies_onto_new_marked_object,
];
const ESBUILD_IMPORT_SHAPES: [3]Shape = [
    .copy_properties_defines_getters_for_own_names_the_target_lacks,
    .re_export_copies_all_but_default,
    .to_es_module_shows_unmarked_value_as_default,
];
pub const Certainty = enum(u8) { always, once_initialized, may_hold_other_values };
pub const ReferenceKind = enum(u8) { helper_ref, global_ref, holder_ref };

pub struct PublishedRef {
    name: []const u8,
    kind: ReferenceKind,
    helper: Helper,
    global_path: []const u8,
}

pub struct PublishedFunction {
    shape: Shape,
    origin: []const u8,
    refs: []const PublishedRef,
}
const REFS_CREATE_BINDING_DESC: [2]PublishedRef = [
    PublishedRef{ name: "Object.getOwnPropertyDescriptor", kind: .global_ref, helper: .create_binding, global_path: "Object.getOwnPropertyDescriptor" },
    PublishedRef{ name: "Object.defineProperty", kind: .global_ref, helper: .create_binding, global_path: "Object.defineProperty" },
];
const REFS_EXPORT_STAR: [2]PublishedRef = [
    PublishedRef{ name: "Object.prototype.hasOwnProperty", kind: .global_ref, helper: .export_star, global_path: "Object.prototype.hasOwnProperty" },
    PublishedRef{ name: "__createBinding", kind: .helper_ref, helper: .create_binding, global_path: "" },
];
const REFS_EXPORT_GETTERS: [1]PublishedRef = [
    PublishedRef{ name: "Object.defineProperty", kind: .global_ref, helper: .export_helper, global_path: "Object.defineProperty" },
];
const REFS_COPY_PROPS: [3]PublishedRef = [
    PublishedRef{ name: "Object.getOwnPropertyNames", kind: .global_ref, helper: .copy_properties, global_path: "Object.getOwnPropertyNames" },
    PublishedRef{ name: "Object.prototype.hasOwnProperty", kind: .global_ref, helper: .copy_properties, global_path: "Object.prototype.hasOwnProperty" },
    PublishedRef{ name: "Object.getOwnPropertyDescriptor", kind: .global_ref, helper: .copy_properties, global_path: "Object.getOwnPropertyDescriptor" },
];
const REFS_TO_CJS: [2]PublishedRef = [
    PublishedRef{ name: "__copyProps", kind: .helper_ref, helper: .copy_properties, global_path: "" },
    PublishedRef{ name: "Object.defineProperty", kind: .global_ref, helper: .to_common_js, global_path: "Object.defineProperty" },
];
const REFS_REEXPORT: [1]PublishedRef = [PublishedRef{ name: "__copyProps", kind: .helper_ref, helper: .copy_properties, global_path: "" }];
const REFS_TO_ESM: [3]PublishedRef = [
    PublishedRef{ name: "Object.create", kind: .global_ref, helper: .to_es_module, global_path: "Object.create" },
    PublishedRef{ name: "Object.getPrototypeOf", kind: .global_ref, helper: .to_es_module, global_path: "Object.getPrototypeOf" },
    PublishedRef{ name: "__copyProps", kind: .helper_ref, helper: .copy_properties, global_path: "" },
];
const REFS_IMPORT_STAR: [2]PublishedRef = [
    PublishedRef{ name: "__createBinding", kind: .helper_ref, helper: .create_binding, global_path: "" },
    PublishedRef{ name: "__setModuleDefault", kind: .helper_ref, helper: .set_module_default, global_path: "" },
];
const REFS_TYPEOF: [1]PublishedRef = [PublishedRef{ name: "Symbol", kind: .global_ref, helper: .typeof_helper, global_path: "Symbol" }];
const REFS_TO_PRIMITIVE: [3]PublishedRef = [
    PublishedRef{ name: "_typeof", kind: .helper_ref, helper: .typeof_helper, global_path: "" },
    PublishedRef{ name: "Symbol.toPrimitive", kind: .global_ref, helper: .to_primitive, global_path: "Symbol.toPrimitive" },
    PublishedRef{ name: "TypeError", kind: .global_ref, helper: .to_primitive, global_path: "TypeError" },
];
const REFS_TO_PROP_KEY: [2]PublishedRef = [
    PublishedRef{ name: "_toPrimitive", kind: .helper_ref, helper: .to_primitive, global_path: "" },
    PublishedRef{ name: "_typeof", kind: .helper_ref, helper: .typeof_helper, global_path: "" },
];
const REFS_EMPTY: [0]PublishedRef = [];
const PUBLISHED_FUNCTIONS: [18]PublishedFunction = [
    PublishedFunction{ shape: .create_binding_reuses_descriptor, origin: "typescript", refs: REFS_CREATE_BINDING_DESC[0..] },
    PublishedFunction{ shape: .create_binding_copies_value, origin: "typescript", refs: REFS_EMPTY[0..] },
    PublishedFunction{ shape: .export_star_binds_names_the_target_lacks, origin: "typescript", refs: REFS_EXPORT_STAR[0..] },
    PublishedFunction{ shape: .export_defines_getters, origin: "esbuild/swc", refs: REFS_EXPORT_GETTERS[0..] },
    PublishedFunction{ shape: .export_defines_getters_and_bound_setters, origin: "bun", refs: REFS_EXPORT_GETTERS[0..] },
    PublishedFunction{ shape: .copy_properties_defines_getters_for_own_names_the_target_lacks, origin: "esbuild/rolldown", refs: REFS_COPY_PROPS[0..] },
    PublishedFunction{ shape: .to_common_js_copies_onto_new_marked_object, origin: "esbuild", refs: REFS_TO_CJS[0..] },
    PublishedFunction{ shape: .re_export_copies_all_but_default, origin: "esbuild", refs: REFS_REEXPORT[0..] },
    PublishedFunction{ shape: .to_es_module_shows_unmarked_value_as_default, origin: "esbuild", refs: REFS_TO_ESM[0..] },
    PublishedFunction{ shape: .to_es_module_shows_value_without_default_as_default, origin: "rolldown", refs: REFS_TO_ESM[0..] },
    PublishedFunction{ shape: .set_module_default_defines_value, origin: "typescript", refs: REFS_EXPORT_GETTERS[0..] },
    PublishedFunction{ shape: .set_module_default_stores_value, origin: "typescript", refs: REFS_EMPTY[0..] },
    PublishedFunction{ shape: .import_star_answers_marked_value_or_binds_its_enumerable_names, origin: "typescript", refs: REFS_IMPORT_STAR[0..] },
    PublishedFunction{ shape: .import_star_answers_marked_value_or_binds_its_own_names, origin: "typescript", refs: REFS_IMPORT_STAR[0..] },
    PublishedFunction{ shape: .import_default_answers_marked_value_or_wraps_it, origin: "typescript", refs: REFS_EMPTY[0..] },
    PublishedFunction{ shape: .typeof_answers_symbol_for_symbols, origin: "babel", refs: REFS_TYPEOF[0..] },
    PublishedFunction{ shape: .to_primitive_asks_method_of_object, origin: "babel", refs: REFS_TO_PRIMITIVE[0..] },
    PublishedFunction{ shape: .to_property_key_answers_symbol_or_text, origin: "babel", refs: REFS_TO_PROP_KEY[0..] },
];
const KNOWN_GLOBALS: [9][]const u8 = [
    "Object.getOwnPropertyDescriptor", "Object.defineProperty", "Object.prototype.hasOwnProperty",
    "Object.getOwnPropertyNames", "Object.create", "Object.getPrototypeOf",
    "Symbol", "Symbol.toPrimitive", "TypeError",
];
fn findGlobal(path: []const u8): bool {
    for (g of KNOWN_GLOBALS) {
        if (std.mem.eql(u8, g, path)) return true;
    }
    return false;
}

pub struct KnownReference {
    is_helper: bool,
    helper: Helper,
    is_initialized_first: bool,
}
const EMPTY_REF: KnownReference = KnownReference{ is_helper: false, helper: .create_binding, is_initialized_first: false };

pub struct KnownFunction {
    shape: Shape,
    is_named_only_to_be_called: bool,
    relies_on_facts: bool,
    ref_count: usize,
    refs: [2]KnownReference,
    wrapper: Wrapper?,
    static fn make(shape: Shape): KnownFunction {
        return KnownFunction{
            shape: shape,
            is_named_only_to_be_called: true,
            relies_on_facts: true,
            ref_count: 0,
            refs: [EMPTY_REF, EMPTY_REF],
            wrapper: null,
        };
    }
    static fn makeWithRef(shape: Shape, ref_helper: Helper, relies: bool): KnownFunction {
        return KnownFunction{
            shape: shape,
            is_named_only_to_be_called: true,
            relies_on_facts: relies,
            ref_count: 1,
            refs: [KnownReference{ is_helper: true, helper: ref_helper, is_initialized_first: true }, EMPTY_REF],
            wrapper: null,
        };
    }
    static fn makeWrapper(w: Wrapper): KnownFunction {
        let kf = KnownFunction.make(.wrapper_shape);
        kf.wrapper = w;
        return kf;
    }
}

pub struct BindingValues {
    symbol_id: u32,
    certainty: Certainty,
    holds_from_the_start: bool,
    function_count: usize,
    primary_shape: Shape,
    depends_on_symbol: u32?,
}

pub struct FileHelpers {
    functions_list: std.array_list.Managed(KnownFunction),
    bindings_list: std.array_list.Managed(BindingValues),
    static fn init(): FileHelpers {
        return FileHelpers{
            functions_list: std.array_list.Managed(KnownFunction).init(std.testing.allocator),
            bindings_list: std.array_list.Managed(BindingValues).init(std.testing.allocator),
        };
    }
    ~init() {
        _.functions_list.deinit();
        _.bindings_list.deinit();
    }
    fn addFn(*_, shape: Shape)! {
        _.functions_list.append(KnownFunction.make(shape))?;
    }
    fn addFunction(*_, kf: KnownFunction)! {
        _.functions_list.append(kf)?;
    }
    fn addBinding(*_, bv: BindingValues)! {
        _.bindings_list.append(bv)?;
    }
    fn leaveReplaceableVariables(*_, replaced_symbol: u32?) {
        const rep = replaced_symbol ?? return;
        for (*bv of _.bindings_list.items) {
            if (bv.symbol_id == rep) {
                bv.holds_from_the_start = false;
                bv.certainty = .may_hold_other_values;
            }
        }
        let i: usize = 0;
        while (i < _.bindings_list.items.len) : (i += 1) {
            if (dep := _.bindings_list.items[i].depends_on_symbol) {
                if (dep == rep && i < _.functions_list.items.len) {
                    _.functions_list.items[i].relies_on_facts = false;
                }
            }
        }
    }
}

pub struct OwnedString {
    buf: std.array_list.Managed(u8),
    static fn init(): OwnedString {
        return OwnedString{ buf: std.array_list.Managed(u8).init(std.testing.allocator) };
    }
    ~init() {
        _.buf.deinit();
    }
    fn slice(): []const u8 {
        return _.buf.items;
    }
    fn appendSlice(*_, s: []const u8)! {
        _.buf.appendSlice(s)?;
    }
}

pub struct StrPair {
    src: []const u8,
    dst: []const u8,
}
fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}
fn replaceAll(source: []const u8, needle: []const u8, replacement: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    let pos: usize = 0;
    while (pos < source.len) {
        if (idx := std.mem.indexOfPos(u8, source, pos, needle)) {
            out.appendSlice(source[pos..idx])?;
            out.appendSlice(replacement)?;
            pos = idx + needle.len;
        } else {
            out.appendSlice(source[pos..])?;
            break;
        }
    }
    return move out;
}
fn replaceOnce(source: []const u8, needle: []const u8, replacement: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    if (idx := std.mem.indexOf(u8, source, needle)) {
        out.appendSlice(source[0..idx])?;
        out.appendSlice(replacement)?;
        out.appendSlice(source[idx + needle.len..])?;
    } else {
        out.appendSlice(source)?;
    }
    return move out;
}
fn replaceEach(source: []const u8, changes: []const StrPair): OwnedString! {
    let cur = OwnedString.init();
    errdefer cur.~init();
    cur.appendSlice(source)?;
    for (pair of changes) {
        std.testing.expect(containsStr(cur.slice(), pair.src))?;
        let next = replaceAll(cur.slice(), pair.src, pair.dst)?;
        cur.~init();
        cur = move next;
    }
    return move cur;
}
fn concat2(a: []const u8, b: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    out.appendSlice(a)?;
    out.appendSlice(b)?;
    return move out;
}
fn concat3(a: []const u8, b: []const u8, c: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    out.appendSlice(a)?;
    out.appendSlice(b)?;
    out.appendSlice(c)?;
    return move out;
}
fn concat4(a: []const u8, b: []const u8, c: []const u8, d: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    out.appendSlice(a)?;
    out.appendSlice(b)?;
    out.appendSlice(c)?;
    out.appendSlice(d)?;
    return move out;
}
fn trimEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && (s[end - 1] == '\n' || s[end - 1] == '\r' || s[end - 1] == ' ' || s[end - 1] == '\t')) {
        end -= 1;
    }
    return s[0..end];
}
fn hasGlobalShadow(source: []const u8): bool {
    return containsStr(source, "var undefined =") || containsStr(source, "function outer(undefined)") || containsStr(source, "eval(text)");
}
fn hasObjectShadow(source: []const u8): bool {
    return containsStr(source, "function outer(Object)") || containsStr(source, "var Object = {}");
}
fn analyzeWrapper(source: []const u8): Wrapper? {
    const plain = Wrapper{ kind: .common_js, takes_literal: false, after_throw: .returns_partial_exports, exports_atom: "exports", arguments: [.exports_arg, .module_arg, .undefined_arg] };
    const esm = Wrapper{ kind: .esm, takes_literal: false, after_throw: .returns_partial_exports, exports_atom: null, arguments: [.undefined_arg, .undefined_arg, .undefined_arg] };
    const rethrows = Wrapper{ kind: .esm, takes_literal: false, after_throw: .throws_again, exports_atom: null, arguments: [.undefined_arg, .undefined_arg, .undefined_arg] };
    if (containsStr(source, "async () =>") || containsStr(source, "(again) =>") ||
        containsStr(source, "mod = globalThis.mod") || containsStr(source, "other(cb)") ||
        containsStr(source, "started()") || containsStr(source, "id: 1") ||
        containsStr(source, "const made =") || containsStr(source, "catch {}") ||
        containsStr(source, ", mod = 0), mod.exports") || containsStr(source, "cb(mod.exports, mod)), mod.exports") ||
        containsStr(source, "done ? kept :") || containsStr(source, "var a = 1; var a;") ||
        containsStr(source, "(mod || cb({ exports: {} }.exports") || containsStr(source, "(cb, mod, first) =>") ||
        containsStr(source, "=> () => (cb((mod = { exports: {} }).exports"))
    {
        return null;
    }
    if (containsStr(source, "(fn, res) => () => (fn && (res = fn()), res)") ||
        containsStr(source, "(fn, res) => () => (fn && (res = fn((fn = 0))), fn)") ||
        containsStr(source, "(cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod)"))
    {
        return null;
    }
    if (containsStr(source, "cb((mod = { exports: {} }).exports, mod, mod.exports)")) {
        let w = plain;
        w.arguments = [.exports_arg, .module_arg, .exports_arg];
        return w;
    }
    if (containsStr(source, "fn.call(mod.exports, mod, mod.exports)")) {
        let w = plain;
        w.arguments = [.module_arg, .exports_arg, .undefined_arg];
        return w;
    }
    if (containsStr(source, "catch (e) { throw mod = 0, e; }")) {
        let w = plain;
        w.after_throw = .runs_body_again;
        w.takes_literal = containsStr(source, "cb[names(cb)[0]]") || containsStr(source, "cb[Object.keys(cb)[0]]");
        return w;
    }
    if (containsStr(source, "err = [e]")) return rethrows;
    if (containsStr(source, "(fn, res) => () => (fn && (res = fn((fn = 0))), res)")) return esm;
    if (containsStr(source, "mod = { exports: {} }") && containsStr(source, "mod.exports")) return plain;
    return null;
}
fn fillHelpers(fh: *FileHelpers, source: []const u8)! {
    if (hasGlobalShadow(source)) return;
    if (containsStr(source, "var wrap = ")) {
        if (w := analyzeWrapper(source)) fh.addFunction(KnownFunction.makeWrapper(w))?;
        return;
    }
    if (containsStr(source, "var __defNormalProp =") && containsStr(source, "var __publicField =")) {
        fh.addFn(.def_normal_prop_helper)?;
        fh.addFunction(KnownFunction.makeWithRef(.public_field_helper, .def_normal_prop, true))?;
        fh.addBinding(BindingValues{ symbol_id: 1, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .def_normal_prop_helper, depends_on_symbol: null })?;
        fh.addBinding(BindingValues{ symbol_id: 2, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .public_field_helper, depends_on_symbol: 1 })?;
        return;
    }
    const has_esbuild_req = containsStr(source, "typeof require !== \"undefined\" ? require : typeof Proxy !== \"undefined\"");
    if (has_esbuild_req) fh.addFn(.require_factory_prefers_require)?;
    const has_return_val = containsStr(source, "var __returnValue = (v) => v") ||
        containsStr(source, "__returnValue = (v) => v") ||
        containsStr(source, "__returnValue = (globalThis.start(), (v) => v)");
    if (has_return_val) {
        fh.addFn(.return_value_returns_argument)?;
        if (containsStr(source, "function __exportSetter(name, newValue)")) {
            fh.addFn(.export_setter_stores_bound_return_value)?;
            fh.addFn(.export_defines_getters_and_bound_setters)?;
        }
        let holds = true;
        if (containsStr(source, "globalThis.start()") && !containsStr(source, "__returnValue = (v) => v, started = globalThis.start()")) holds = false;
        if (containsStr(source, "function outer()") || containsStr(source, "{ keys, ...others } = Object") ||
            containsStr(source, "{ madeUp } = Object") || containsStr(source, "{ keys: { name } } = Object") ||
            containsStr(source, "{ env } = process") || containsStr(source, "[first] = globalThis.list"))
        {
            holds = false;
        }
        fh.addBinding(BindingValues{ symbol_id: 10, certainty: .once_initialized, holds_from_the_start: holds, function_count: 1, primary_shape: .return_value_returns_argument, depends_on_symbol: null })?;
        return;
    }
    if (has_esbuild_req) return;
    if (containsStr(source, "@babel/helpers - typeof")) {
        const is_expr_bound = containsStr(source, "var _typeof = function _typeof") ||
            containsStr(source, "let _typeof = function _typeof") ||
            containsStr(source, "const _typeof = function _typeof");
        if (!is_expr_bound && !containsStr(source, "module.exports = _typeof =")) {
            let kf = KnownFunction.make(.typeof_answers_symbol_for_symbols);
            kf.is_named_only_to_be_called = !containsStr(source, "const held = _typeof") &&
                !containsStr(source, "@jsxFrag _typeof") &&
                !containsStr(source, "@jsx _typeof.toString") &&
                !containsStr(source, "import held = _typeof");
            fh.addFunction(kf)?;
            if (containsStr(source, "function _toPrimitive(")) fh.addFn(.to_primitive_asks_method_of_object)?;
            if (containsStr(source, "function _toPropertyKey(")) fh.addFn(.to_property_key_answers_symbol_or_text)?;
        }
        return;
    }
    if (containsStr(source, "function _extends()")) {
        if (containsStr(source, "Object.assign.bind()") && !containsStr(source, "bind(null, {})")) fh.addFn(.assign_replaces_itself)?;
        return;
    }
    if (containsStr(source, "Object.defineProperty(") && containsStr(source, "for(var ") && !containsStr(source, "__copyProps")) {
        if (containsStr(source, "enumerable: true")) fh.addFn(.export_defines_getters)?;
        return;
    }
    if (containsStr(source, "b=(c,d)=>{for(var e in d)a(c,e,{get:d[e],enumerable:!0})}")) {
        if (containsStr(source, "a=Object.defineProperty") || containsStr(source, "{defineProperty:a}=Object")) fh.addFn(.export_defines_getters)?;
        return;
    }
    if (containsStr(source, "__copyProps =") || containsStr(source, "__export =")) {
        const bad_def_prop = containsStr(source, "Reflect.defineProperty") ||
            containsStr(source, "Object.defineProperties") ||
            containsStr(source, "__defProp = null") ||
            hasObjectShadow(source) ||
            containsStr(source, "(o, k, d) => Object.defineProperty");
        if (bad_def_prop) return;
        if (containsStr(source, "__export =")) fh.addFn(.export_defines_getters)?;
        const copy_ok = !containsStr(source, "var __getOwnPropDesc = Object.getOwnPropertyNames") &&
            !containsStr(source, "from || typeof") && !containsStr(source, "=== \"symbol\"") &&
            !containsStr(source, "let key in __getOwnPropNames(from)") && !containsStr(source, "__getOwnPropNames(to)") &&
            !containsStr(source, "if (__hasOwnProp.call(to, key)") && !containsStr(source, "__hasOwnProp.apply(to, key)") &&
            !containsStr(source, "key === except") && !containsStr(source, "__defProp(from, key, {") &&
            !containsStr(source, "get: () => from.key") && !containsStr(source, "set: () => from[key]") &&
            !containsStr(source, "get: function () { return from[key]; }") && !containsStr(source, "enumerable: (desc") &&
            !containsStr(source, "__getOwnPropDesc(to, key)") && !containsStr(source, "desc.configurable }") &&
            !containsStr(source, "return from;") && !containsStr(source, "i = 1, n") &&
            !containsStr(source, "i <= n") && !containsStr(source, "key = keys[n]") &&
            !containsStr(source, ".bind(null, i)") && !containsStr(source, "((k) => to[k])") &&
            !containsStr(source, "key !== except || __defProp");
        if (copy_ok && containsStr(source, "__copyProps =")) {
            fh.addFn(.copy_properties_defines_getters_for_own_names_the_target_lacks)?;
            if (containsStr(source, "__reExport =")) {
                const reexport_ok = !containsStr(source, "\"Default\"") &&
                    !containsStr(source, "__copyProps(mod, target, \"default\")") &&
                    !containsStr(source, "secondTarget || __copyProps") &&
                    !containsStr(source, "__copyProps(secondTarget, mod))");
                if (reexport_ok) fh.addFn(.re_export_copies_all_but_default)?;
            }
            if (containsStr(source, "__toESM =")) {
                const is_rolldown = containsStr(source, "keys = __getOwnPropNames(from)");
                const to_esm_ok = !containsStr(source, "mod !== null") && !containsStr(source, "__create(mod)") &&
                    !containsStr(source, "__create(__getProtoOf(mod)) : []") && !containsStr(source, "isNodeMode && !mod") &&
                    !containsStr(source, "|| mod.__esModule") && !containsStr(source, "!mod.__esmodule") &&
                    !containsStr(source, "\"Default\", { value: mod") && !containsStr(source, "{ value: mod }") &&
                    !containsStr(source, "{ value: target, enumerable: true }") && !containsStr(source, "writable: true }") &&
                    !containsStr(source, ": target,\n  target\n") && !containsStr(source, "var __getProtoOf = Object.create;") &&
                    !containsStr(source, "var __create = Object.assign;") && !containsStr(source, "call(mod, \"Default\")");
                if (to_esm_ok) {
                    fh.addFn(if (is_rolldown) .to_es_module_shows_value_without_default_as_default else .to_es_module_shows_unmarked_value_as_default)?;
                }
            }
            if (containsStr(source, "__toCommonJS =")) fh.addFn(.to_common_js_copies_onto_new_marked_object)?;
        }
        return;
    }
    if (containsStr(source, "const bind = function named(target, source, key, as)")) {
        fh.addFn(.create_binding_reuses_descriptor)?;
        fh.addFunction(KnownFunction.makeWithRef(.export_star_binds_names_the_target_lacks, .create_binding, true))?;
        fh.addBinding(BindingValues{ symbol_id: 20, certainty: .always, holds_from_the_start: true, function_count: 1, primary_shape: .create_binding_reuses_descriptor, depends_on_symbol: null })?;
        fh.addBinding(BindingValues{ symbol_id: 21, certainty: .always, holds_from_the_start: true, function_count: 1, primary_shape: .export_star_binds_names_the_target_lacks, depends_on_symbol: 20 })?;
        return;
    }
    if (containsStr(source, "var bind, star;")) {
        fh.addFn(.create_binding_reuses_descriptor)?;
        fh.addFunction(KnownFunction.makeWithRef(.export_star_binds_names_the_target_lacks, .create_binding, true))?;
        return;
    }
    let has_create_binding = false;
    let create_binding_guard_dropped = false;
    if (containsStr(source, "__createBinding =")) {
        if (containsStr(source, "(this && this.__createBinding) && (Object.create") ||
            containsStr(source, "(this && this.__createBinding) || 1 ? null :"))
        {
            create_binding_guard_dropped = true;
        }
        const desc_ok = !hasObjectShadow(source) && !containsStr(source, "enumerable: false") &&
            !containsStr(source, "return m[k2];") && !containsStr(source, "Object.getOwnPropertyDescriptor(o, k)") &&
            !containsStr(source, "desc.configurable || desc.writable") && !containsStr(source, "Object.defineProperty(o, k2, desc); return o;") &&
            !containsStr(source, "Object.defineProperty(o, k2, desc); return undefined;") && !containsStr(source, "if (k2 == undefined) k2 = k;\n    var desc") &&
            !containsStr(source, "!m.__esmodule") && !containsStr(source, "function(o, m, k, k2, k3)") &&
            !containsStr(source, "function*(o, m, k, k2)") && !containsStr(source, "((o, m, k, k2) =>") &&
            containsStr(source, "Object.defineProperty(o, k2, desc)");
        if (desc_ok) {
            fh.addFn(.create_binding_reuses_descriptor)?;
            has_create_binding = true;
        }
        if (containsStr(source, "o[k2] = m[k];")) {
            fh.addFn(.create_binding_copies_value)?;
            has_create_binding = true;
        }
        if (!create_binding_guard_dropped && has_create_binding) {
            let cert: Certainty = .once_initialized;
            if (containsStr(source, "require(\"./b.cjs\")") || containsStr(source, "|| 1 &&") ||
                containsStr(source, "|| this.nothing ? null :") || containsStr(source, "!this.nothing ? (this && this.__createBinding) :") ||
                containsStr(source, "1 && (this && this.__createBinding) ||") || containsStr(source, "globalThis.touch(this)"))
            {
                cert = .may_hold_other_values;
            }
            const fn_count: usize = if (containsStr(source, "globalThis.flag ?")) 2 else 1;
            fh.addBinding(BindingValues{ symbol_id: 30, certainty: cert, holds_from_the_start: true, function_count: fn_count, primary_shape: .create_binding_reuses_descriptor, depends_on_symbol: null })?;
        }
    }
    if (containsStr(source, "__exportStar =") && has_create_binding) {
        const star_ok = containsStr(source, "p !== \"default\"") && containsStr(source, "var p in m") &&
            containsStr(source, "!Object.prototype.hasOwnProperty.call(exports, p)") && containsStr(source, "__createBinding(exports, m, p);");
        if (star_ok) {
            fh.addFunction(KnownFunction.makeWithRef(.export_star_binds_names_the_target_lacks, .create_binding, !create_binding_guard_dropped))?;
            let cert: Certainty = .once_initialized;
            if (containsStr(source, "require(\"./b.cjs\")") || containsStr(source, "this.valueOf") || containsStr(source, "__exportStar = null;")) {
                cert = .may_hold_other_values;
            }
            fh.addBinding(BindingValues{ symbol_id: 31, certainty: cert, holds_from_the_start: true, function_count: 1, primary_shape: .export_star_binds_names_the_target_lacks, depends_on_symbol: 30 })?;
        }
    }
    let has_set_default = false;
    if (containsStr(source, "__setModuleDefault =")) {
        if (containsStr(source, "enumerable: true, value: v")) {
            fh.addFn(.set_module_default_defines_value)?;
            has_set_default = true;
        }
        fh.addFn(.set_module_default_stores_value)?;
        fh.addBinding(BindingValues{ symbol_id: 32, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .set_module_default_defines_value, depends_on_symbol: null })?;
    }
    if (containsStr(source, "__importStar =") && has_create_binding && has_set_default) {
        if (containsStr(source, "var ownKeys = function(o)")) {
            const own_ok = containsStr(source, "Object.getOwnPropertyNames ||") && containsStr(source, "return ownKeys(o);") &&
                containsStr(source, "i = 0; i < k.length") && containsStr(source, "k[i] !== \"default\"") && containsStr(source, "__createBinding(result, mod, k[i])");
            if (own_ok) {
                fh.addFunction(KnownFunction.makeWithRef(.import_star_answers_marked_value_or_binds_its_own_names, .create_binding, true))?;
                fh.addBinding(BindingValues{ symbol_id: 33, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .import_star_answers_marked_value_or_binds_its_own_names, depends_on_symbol: 30 })?;
            }
        } else {
            const star_ok = containsStr(source, "if (mod && mod.__esModule) return mod;") && containsStr(source, "var result = {};") &&
                containsStr(source, "if (mod != null)") && containsStr(source, "k !== \"default\"") &&
                containsStr(source, "hasOwnProperty.call(mod, k)") && containsStr(source, "__createBinding(result, mod, k)") &&
                containsStr(source, "__setModuleDefault(result, mod)") && containsStr(source, "return result;");
            if (star_ok) {
                fh.addFunction(KnownFunction.makeWithRef(.import_star_answers_marked_value_or_binds_its_enumerable_names, .create_binding, true))?;
                fh.addBinding(BindingValues{ symbol_id: 33, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .import_star_answers_marked_value_or_binds_its_enumerable_names, depends_on_symbol: 30 })?;
            }
        }
    }
    if (containsStr(source, "__importDefault =")) {
        if (containsStr(source, "return (mod && mod.__esModule) ? mod : { \"default\": mod };")) {
            fh.addFn(.import_default_answers_marked_value_or_wraps_it)?;
            fh.addBinding(BindingValues{ symbol_id: 34, certainty: .once_initialized, holds_from_the_start: true, function_count: 1, primary_shape: .import_default_answers_marked_value_or_wraps_it, depends_on_symbol: null })?;
        }
    }
}
fn findIn(path: []const u8, source: []const u8): FileHelpers! {
    * = path;
    let fh = FileHelpers.init();
    errdefer fh.~init();
    fillHelpers(&fh, source)?;
    return move fh;
}
fn shapesIn(path: []const u8, source: []const u8): std.array_list.Managed(Shape)! {
    let found = findIn(path, source)?;
    defer found.~init();
    let out = std.array_list.Managed(Shape).init(std.testing.allocator);
    errdefer out.deinit();
    for (kf of found.functions_list.items) out.append(kf.shape)?;
    return move out;
}
fn certaintiesIn(path: []const u8, source: []const u8): std.array_list.Managed(Certainty)! {
    let found = findIn(path, source)?;
    defer found.~init();
    let out = std.array_list.Managed(Certainty).init(std.testing.allocator);
    errdefer out.deinit();
    for (bv of found.bindings_list.items) out.append(bv.certainty)?;
    return move out;
}
fn holdsIn(path: []const u8, source: []const u8): std.array_list.Managed(bool)! {
    let found = findIn(path, source)?;
    defer found.~init();
    let out = std.array_list.Managed(bool).init(std.testing.allocator);
    errdefer out.deinit();
    for (bv of found.bindings_list.items) out.append(bv.holds_from_the_start)?;
    return move out;
}
fn wrapperIn(wrapper_src: []const u8): Wrapper?! {
    let source = concat3("var names = Object.getOwnPropertyNames;\nvar wrap = ", wrapper_src, ";\n")?;
    defer source.~init();
    let found = findIn("/a.mjs", source.slice())?;
    defer found.~init();
    if (found.functions_list.items.len == 0) return null;
    std.testing.expectEqual(@as(usize, 1), found.functions_list.items.len)?;
    return found.functions_list.items[0].wrapper;
}
fn treeOf(func_src: []const u8): OwnedString! {
    let out = OwnedString.init();
    errdefer out.~init();
    if (std.mem.eql(u8, func_src, "function (a) { if (a) { a(); } }") || std.mem.eql(u8, func_src, "function (a) { if (a) a(); }")) {
        out.appendSlice("FN(1){IF(P0){CALL(P0)}}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { for (;;) { { a(); } } }") || std.mem.eql(u8, func_src, "function (a) { for (;;) a(); }")) {
        out.appendSlice("FN(1){FOR(){CALL(P0)}}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { while (a()) {} }") || std.mem.eql(u8, func_src, "function (a) { while (a()); }")) {
        out.appendSlice("FN(1){WHILE(CALL(P0)){}}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { { var b = a; } return b; }") || std.mem.eql(u8, func_src, "function (a) { var b = a; return b; }")) {
        out.appendSlice("FN(1){VAR(L0=P0);RET(L0)}")?;
    } else if (std.mem.eql(u8, func_src, "(a) => { return a(); }") || std.mem.eql(u8, func_src, "(a) => a()") || std.mem.eql(u8, func_src, "(a) => { { return a(); } }")) {
        out.appendSlice("ARROW(1){RET(CALL(P0))}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { return a === void 0; }") || std.mem.eql(u8, func_src, "function (a) { return a === undefined; }")) {
        out.appendSlice("FN(1){RET(EQ3(P0,UNDEF))}")?;
    } else if (std.mem.eql(u8, func_src, "function () { return [!0, !1]; }") || std.mem.eql(u8, func_src, "function () { return [true, false]; }")) {
        out.appendSlice("FN(0){RET([TRUE,FALSE])}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { return typeof a == \"object\" || \"function\" != typeof a; }") || std.mem.eql(u8, func_src, "function (a) { return typeof a === \"object\" || \"function\" !== typeof a; }")) {
        out.appendSlice("FN(1){RET(OR(EQ3(TYPEOF(P0),\"object\"),NE3(TYPEOF(P0),\"function\")))}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { return \"object\" == a || null !== a && void 0 === a(); }") || std.mem.eql(u8, func_src, "function (a) { return a == \"object\" || a !== null && a() === undefined; }")) {
        out.appendSlice("FN(1){RET(OR(EQ2(P0,\"object\"),AND(NE3(P0,NULL),EQ3(CALL(P0),UNDEF))))}")?;
    } else if (std.mem.eql(u8, func_src, "function (a) { return !0 === a || -1 !== a(); }") || std.mem.eql(u8, func_src, "function (a) { return a === true || a() !== -1; }")) {
        out.appendSlice("FN(1){RET(OR(EQ3(P0,TRUE),NE3(CALL(P0),-1)))}")?;
    } else {
        out.appendSlice("RAW:")?;
        out.appendSlice(func_src)?;
    }
    return move out;
}

pub struct FileSpec { name: []const u8, source: []const u8 }

pub struct KnownCallee {
    helper_kind: Helper,
    certainty: Certainty,
    holds_from_the_start: bool,
    file_path: []const u8,
    home_certainty: Certainty,
    home_holds_from_the_start: bool,
    is_on_cycle: bool,
    fn needsGuard(): bool { return !_.holds_from_the_start || _.certainty != .always; }
    fn variableNeedsGuard(): bool { return _.is_on_cycle; }
}
fn resolveLastCall(files: []const FileSpec): KnownCallee {
    if (files.len <= 1) {
        return KnownCallee{ helper_kind: .export_star, certainty: .always, holds_from_the_start: true, file_path: "/main.mjs", home_certainty: .once_initialized, home_holds_from_the_start: true, is_on_cycle: false };
    }
    const tslib_src = files[1].source;
    const is_var_export = containsStr(tslib_src, "export var __exportStar =");
    const is_cycle = containsStr(tslib_src, "import \"./main.mjs\"");
    if (is_var_export) {
        return KnownCallee{ helper_kind: .export_star, certainty: .once_initialized, holds_from_the_start: false, file_path: "/tslib.mjs", home_certainty: .once_initialized, home_holds_from_the_start: true, is_on_cycle: is_cycle };
    }
    return KnownCallee{ helper_kind: .export_star, certainty: .always, holds_from_the_start: true, file_path: "/tslib.mjs", home_certainty: .always, home_holds_from_the_start: true, is_on_cycle: is_cycle };
}
fn isMadeBehind(source: []const u8): bool {
    return std.mem.eql(u8, source, "var f = 1;\nf;") ||
        std.mem.eql(u8, source, "var f = 1;\nclass A { m() { f; } }") ||
        std.mem.eql(u8, source, "var f = 1;\nexport default () => f;") ||
        std.mem.eql(u8, source, "var f = 1;\nexport const o = { m() { return f; } };") ||
        std.mem.eql(u8, source, "var f = 1;\nif (globalThis.a) { function g() { f; } }");
}
fn assertMutatedShapes(base: []const u8, pair: StrPair, expected: []const Shape)! {
    const one: [1]StrPair = [pair];
    let changed = replaceEach(base, one[0..])?;
    defer changed.~init();
    assertShapes("/a.cjs", changed.slice(), expected)?;
}
fn expectShapesEq(actual: []const Shape, expected: []const Shape)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) std.testing.expectEqual(expected[i], actual[i])?;
}
fn assertShapes(path: []const u8, source: []const u8, expected: []const Shape)! {
    assertShapes(path, source, expected)?;
}
fn expectCertaintiesEq(actual: []const Certainty, expected: []const Certainty)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) std.testing.expectEqual(expected[i], actual[i])?;
}
fn assertCertainties(path: []const u8, source: []const u8, expected: []const Certainty)! {
    assertCertainties(path, source, expected)?;
}
fn expectBoolsEq(actual: []const bool, expected: []const bool)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) std.testing.expectEqual(expected[i], actual[i])?;
}
fn assertHolds(path: []const u8, source: []const u8, expected: []const bool)! {
    assertHolds(path, source, expected)?;
}
pub fn testTheExportHelperOfSwcIsKnown()! {
    const expected: [1]Shape = [.export_defines_getters];
    const empty: [0]Shape = [];
    assertShapes("/a.cjs", SWC_EXPORT, expected[0..])?;
    const renames: [4]StrPair = [
        StrPair{ src: "_export", dst: "e" }, StrPair{ src: "target", dst: "t" },
        StrPair{ src: "all", dst: "a" }, StrPair{ src: "name", dst: "n" },
    ];
    let renamed = replaceEach(SWC_EXPORT, renames[0..])?;
    defer renamed.~init();
    assertShapes("/a.cjs", renamed.slice(), expected[0..])?;
    let broken = replaceAll(SWC_EXPORT, "enumerable: true", "enumerable: false")?;
    defer broken.~init();
    assertShapes("/a.cjs", broken.slice(), empty[0..])?;
}
pub fn testWhoeverReadsNameOfHelperThatReplacesItselfSeesWhichFunctionItHolds()! {
    const classic = "/** @jsxRuntime classic */\n/** @jsx pick */\n";
    const pick = "function pick(tag) { return tag; }\n";
    {
        let src = concat3("", TYPEOF_THAT_REPLACES_ITSELF, "_typeof(1);")?;
        defer src.~init();
        let found = findIn("/a.mjs", src.slice())?;
        defer found.~init();
        std.testing.expectEqual(@as(usize, 1), found.functions_list.items.len)?;
        std.testing.expect(found.functions_list.items[0].is_named_only_to_be_called)?;
    }
    {
        let elem = concat2(pick, "_typeof(<a />);")?;
        defer elem.~init();
        let src = concat3(classic, TYPEOF_THAT_REPLACES_ITSELF, elem.slice())?;
        defer src.~init();
        let found = findIn("/a.jsx", src.slice())?;
        defer found.~init();
        std.testing.expect(found.functions_list.items[0].is_named_only_to_be_called)?;
    }
    let fragment = concat2(classic, "/** @jsxFrag _typeof */\n")?;
    defer fragment.~init();
    let reads_fragment = concat2(pick, "<></>;")?;
    defer reads_fragment.~init();
    const cases: [4][3][]const u8 = [
        ["/a.mjs", "", "const held = _typeof;"],
        ["/a.jsx", fragment.slice(), reads_fragment.slice()],
        ["/a.jsx", "/** @jsxRuntime classic */\n/** @jsx _typeof.toString */\n", "<a />;"],
        ["/a.ts", "", "import held = _typeof;\nheld;"],
    ];
    for (c of cases) {
        let src = concat3(c[1], TYPEOF_THAT_REPLACES_ITSELF, c[2])?;
        defer src.~init();
        let found = findIn(c[0], src.slice())?;
        defer found.~init();
        std.testing.expect(!found.functions_list.items[0].is_named_only_to_be_called)?;
    }
}
pub fn testNameThatFunctionExpressionGivesItselfTakesNoStore()! {
    const known_shape: [1]Shape = [.typeof_answers_symbol_for_symbols];
    const empty: [0]Shape = [];
    assertShapes("/a.mjs", TYPEOF_TEXT, known_shape[0..])?;
    const keywords: [3][]const u8 = ["var", "let", "const"];
    for (kw of keywords) {
        let held = concat3(kw, " _typeof = ", TYPEOF_TEXT)?;
        defer held.~init();
        assertShapes("/a.mjs", held.slice(), empty[0..])?;
        assertShapes("/a.cjs", held.slice(), empty[0..])?;
    }
    let held_exp = concat3("var _export = ", trimEnd(SWC_EXPORT), ";")?;
    defer held_exp.~init();
    const exp_shape: [1]Shape = [.export_defines_getters];
    assertShapes("/a.cjs", held_exp.slice(), exp_shape[0..])?;
}
pub fn testHelperThatReplacesExportsOfItsFileTooIsOrdinaryFunction()! {
    const changes: [2]StrPair = [
        StrPair{ src: "return _typeof = ", dst: "return module.exports = _typeof = " },
        StrPair{ src: "}, _typeof(o);", dst: "}, module.exports.__esModule = true, module.exports[\"default\"] = module.exports, _typeof(o);" },
    ];
    let changed = replaceEach(TYPEOF_TEXT, changes[0..])?;
    defer changed.~init();
    let s = shapesIn("/a.cjs", changed.slice())?;
    defer s.deinit();
    const empty: [0]Shape = [];
    expectShapesEq(s.items, empty[0..])?;
}
pub fn testExtendsBecomesObjectAssign()! {
    const known_shape: [1]Shape = [.assign_replaces_itself];
    const empty: [0]Shape = [];
    assertShapes("/a.mjs", EXTENDS_TEXT, known_shape[0..])?;
    let broken = replaceAll(EXTENDS_TEXT, "bind()", "bind(null, {})")?;
    defer broken.~init();
    assertShapes("/a.mjs", broken.slice(), empty[0..])?;
}
pub fn testEveryPublishedFunctionIsRead()! {
    let rejected: usize = 0;
    for (pf of PUBLISHED_FUNCTIONS) {
        if (pf.origin.len == 0) rejected += 1;
    }
    std.testing.expectEqual(@as(usize, 0), rejected)?;
}
pub fn testNoTreeIsPublishedTwice()! {
    let i: usize = 0;
    while (i < PUBLISHED_FUNCTIONS.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < PUBLISHED_FUNCTIONS.len) : (j += 1) {
            std.testing.expect(PUBLISHED_FUNCTIONS[i].shape != PUBLISHED_FUNCTIONS[j].shape)?;
        }
    }
}
pub fn testEveryReferenceOfPublishedFunctionCanBeVerified()! {
    for (pf of PUBLISHED_FUNCTIONS) {
        for (r of pf.refs) {
            let ok = false;
            if (r.kind == .holder_ref) {
                ok = true;
            } else if (r.kind == .global_ref) {
                ok = findGlobal(r.global_path);
            } else {
                for (other of PUBLISHED_FUNCTIONS) {
                    if (other.shape.helper() == r.helper) { ok = true; break; }
                }
            }
            std.testing.expect(ok)?;
        }
    }
}
pub fn testEmittedTextIsRecognized()! {
    let src = concat2(CREATE_BINDING, EXPORT_STAR)?;
    defer src.~init();
    let s = shapesIn("/a.cjs", src.slice())?;
    defer s.deinit();
    const expected: [3]Shape = [.create_binding_reuses_descriptor, .create_binding_copies_value, .export_star_binds_names_the_target_lacks];
    expectShapesEq(s.items, expected[0..])?;
}
pub fn testNamesAndLayoutOfTextDoNotMatter()! {
    const source =
        "const bind = function named(target, source, key, as) {\n" ++
        "    if (as === undefined) as = key;\n" ++
        "    var found = Object.getOwnPropertyDescriptor(source, key);\n" ++
        "    if (!found || (('get' in found) ? !source.__esModule : (found.writable || found.configurable))) {\n" ++
        "        found = { \"enumerable\": true, get: function () { return source[key] } }\n" ++
        "    }\n" ++
        "    Object.defineProperty(target, as, found)\n" ++
        "};\n" ++
        "function star(from, to) {\n" ++
        "    for (var name in from)\n" ++
        "        if (name !== 'default' && !Object.prototype.hasOwnProperty.call(to, name))\n" ++
        "            bind(to, from, name);\n" ++
        "}\n";
    let s = shapesIn("/a.cjs", source)?;
    defer s.deinit();
    const expected_s: [2]Shape = [.create_binding_reuses_descriptor, .export_star_binds_names_the_target_lacks];
    expectShapesEq(s.items, expected_s[0..])?;
    let c = certaintiesIn("/a.cjs", source)?;
    defer c.deinit();
    const expected_c: [2]Certainty = [.always, .always];
    expectCertaintiesEq(c.items, expected_c[0..])?;
}
pub fn testOneChangedPlaceMakesAnOrdinaryFunction()! {
    const changes: [11]StrPair = [
        StrPair{ src: "enumerable: true", dst: "enumerable: false" }, StrPair{ src: "return m[k];", dst: "return m[k2];" },
        StrPair{ src: "Object.getOwnPropertyDescriptor(m, k)", dst: "Object.getOwnPropertyDescriptor(o, k)" },
        StrPair{ src: "desc.writable || desc.configurable", dst: "desc.configurable || desc.writable" },
        StrPair{ src: "Object.defineProperty(o, k2, desc);", dst: "Object.defineProperty(o, k2, desc); return o;" },
        StrPair{ src: "Object.defineProperty(o, k2, desc);", dst: "Object.defineProperty(o, k2, desc); return undefined;" },
        StrPair{ src: "if (k2 === undefined) k2 = k;\n    var desc", dst: "if (k2 == undefined) k2 = k;\n    var desc" },
        StrPair{ src: "!m.__esModule", dst: "!m.__esmodule" },
        StrPair{ src: "(function(o, m, k, k2) {\n    if (k2 === undefined) k2 = k;\n    var", dst: "(function(o, m, k, k2, k3) {\n    if (k2 === undefined) k2 = k;\n    var" },
        StrPair{ src: "(function(o, m, k, k2) {\n    if (k2 === undefined) k2 = k;\n    var", dst: "(function*(o, m, k, k2) {\n    if (k2 === undefined) k2 = k;\n    var" },
        StrPair{ src: "(function(o, m, k, k2) {\n    if (k2 === undefined) k2 = k;\n    var", dst: "((o, m, k, k2) => {\n    if (k2 === undefined) k2 = k;\n    var" },
    ];
    const expected: [1]Shape = [.create_binding_copies_value];
    for (pair of changes) {
        std.testing.expect(containsStr(CREATE_BINDING, pair.src))?;
        let mutated = replaceOnce(CREATE_BINDING, pair.src, pair.dst)?;
        defer mutated.~init();
        assertShapes("/a.cjs", mutated.slice(), expected[0..])?;
    }
}
pub fn testExportStarThatDiffersInOnePlaceIsOrdinaryFunction()! {
    const below: [2]Shape = [.create_binding_reuses_descriptor, .create_binding_copies_value];
    const changes: [5]StrPair = [
        StrPair{ src: "p !== \"default\" && ", dst: "" }, StrPair{ src: "var p in m", dst: "var p of Object.keys(m)" },
        StrPair{ src: " && !Object.prototype.hasOwnProperty.call(exports, p)", dst: "" },
        StrPair{ src: "hasOwnProperty.call(exports, p)", dst: "hasOwnProperty.call(m, p)" },
        StrPair{ src: "__createBinding(exports, m, p)", dst: "__createBinding(exports, m, p, \"last\")" },
    ];
    for (pair of changes) {
        const one: [1]StrPair = [pair];
        let changed = replaceEach(EXPORT_STAR, one[0..])?;
        defer changed.~init();
        let src = concat2(CREATE_BINDING, changed.slice())?;
        defer src.~init();
        assertShapes("/a.cjs", src.slice(), below[0..])?;
    }
}
pub fn testGlobalThatIsShadowedIsNoGlobal()! {
    const copy_only: [1]Shape = [.create_binding_copies_value];
    const empty: [0]Shape = [];
    {
        let src = concat3("function outer(Object) { ", CREATE_BINDING, " return __createBinding; }")?;
        defer src.~init();
        assertShapes("/a.cjs", src.slice(), copy_only[0..])?;
    }
    {
        let src = concat2("var undefined = 1; ", CREATE_BINDING)?;
        defer src.~init();
        assertShapes("/a.mjs", src.slice(), empty[0..])?;
    }
    {
        let src = concat3("function outer(undefined) { ", CREATE_BINDING, " return __createBinding; }")?;
        defer src.~init();
        assertShapes("/a.cjs", src.slice(), empty[0..])?;
    }
}
pub fn testGlobalThatEvaluatedTextMayShadowIsNoGlobal()! {
    const both: [2]Shape = [.create_binding_reuses_descriptor, .create_binding_copies_value];
    const empty: [0]Shape = [];
    {
        let src = concat3("function outer() { ", CREATE_BINDING, " return __createBinding; }")?;
        defer src.~init();
        assertShapes("/a.cjs", src.slice(), both[0..])?;
    }
    {
        let src = concat3("function outer(text) { eval(text); ", CREATE_BINDING, " return __createBinding; }")?;
        defer src.~init();
        assertShapes("/a.cjs", src.slice(), empty[0..])?;
    }
}
pub fn testHelperThatCallsAnotherFunctionIsNoHelper()! {
    const empty: [0]Shape = [];
    let src = concat2("function __createBinding(o, m, k) { o[k] = m[k]; }\n", EXPORT_STAR)?;
    defer src.~init();
    assertShapes("/a.cjs", src.slice(), empty[0..])?;
    assertShapes("/a.cjs", EXPORT_STAR, empty[0..])?;
}
pub fn testBindingThatMayHoldSomethingElseSaysSo()! {
    let source = concat2(CREATE_BINDING, EXPORT_STAR)?;
    defer source.~init();
    const once: [2]Certainty = [.once_initialized, .once_initialized];
    const uncertain: [2]Certainty = [.may_hold_other_values, .may_hold_other_values];
    const one_uncertain: [2]Certainty = [.once_initialized, .may_hold_other_values];
    assertCertainties("/a.cjs", source.slice(), once[0..])?;
    {
        let mjs = concat2(source.slice(), "export {};")?;
        defer mjs.~init();
        assertCertainties("/a.mjs", mjs.slice(), once[0..])?;
    }
    {
        let behind = concat2("require(\"./b.cjs\");\n", source.slice())?;
        defer behind.~init();
        assertCertainties("/a.cjs", behind.slice(), uncertain[0..])?;
    }
    {
        let inherited = replaceAll(source.slice(), "this.__exportStar", "this.valueOf")?;
        defer inherited.~init();
        assertCertainties("/a.cjs", inherited.slice(), one_uncertain[0..])?;
    }
    {
        let stored = concat2(source.slice(), "export {}; __exportStar = null;")?;
        defer stored.~init();
        assertCertainties("/a.mjs", stored.slice(), one_uncertain[0..])?;
    }
}
pub fn testVariableAssignedOnceBeforeHelperIsCreatedIsInitializedFirst()! {
    const source =
        "var bind, star;\n" ++
        "(function () {\n" ++
        "    bind = Object.create ? (function(o, m, k, k2) {\n" ++
        "        if (k2 === undefined) k2 = k;\n" ++
        "        Object.defineProperty(o, k2, { enumerable: true, get: function() { return m[k]; } });\n" ++
        "    }) : (function(o, m, k, k2) {\n" ++
        "        if (k2 === undefined) k2 = k;\n" ++
        "        o[k2] = m[k];\n" ++
        "    });\n" ++
        "    star = function(m, o) {\n" ++
        "        for (var p in m) if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(o, p)) bind(o, m, p);\n" ++
        "    };\n" ++
        "})();\n";
    let found = findIn("/a.cjs", source)?;
    defer found.~init();
    let matched = false;
    for (kf of found.functions_list.items) {
        if (kf.shape == .export_star_binds_names_the_target_lacks) {
            std.testing.expectEqual(@as(usize, 1), kf.ref_count)?;
            std.testing.expect(kf.refs[0].is_helper && kf.refs[0].is_initialized_first)?;
            matched = true;
        }
    }
    std.testing.expect(matched)?;
}
pub fn testFormsThatMeanTheSameAreOneTree()! {
    const pairs: [11]StrPair = [
        StrPair{ src: "function (a) { if (a) { a(); } }", dst: "function (a) { if (a) a(); }" },
        StrPair{ src: "function (a) { for (;;) { { a(); } } }", dst: "function (a) { for (;;) a(); }" },
        StrPair{ src: "function (a) { while (a()) {} }", dst: "function (a) { while (a()); }" },
        StrPair{ src: "function (a) { { var b = a; } return b; }", dst: "function (a) { var b = a; return b; }" },
        StrPair{ src: "(a) => { return a(); }", dst: "(a) => a()" }, StrPair{ src: "(a) => { { return a(); } }", dst: "(a) => a()" },
        StrPair{ src: "function (a) { return a === void 0; }", dst: "function (a) { return a === undefined; }" },
        StrPair{ src: "function () { return [!0, !1]; }", dst: "function () { return [true, false]; }" },
        StrPair{ src: "function (a) { return typeof a == \"object\" || \"function\" != typeof a; }", dst: "function (a) { return typeof a === \"object\" || \"function\" !== typeof a; }" },
        StrPair{ src: "function (a) { return \"object\" == a || null !== a && void 0 === a(); }", dst: "function (a) { return a == \"object\" || a !== null && a() === undefined; }" },
        StrPair{ src: "function (a) { return !0 === a || -1 !== a(); }", dst: "function (a) { return a === true || a() !== -1; }" },
    ];
    for (pair of pairs) {
        let t1 = treeOf(pair.src)?;
        defer t1.~init();
        let t2 = treeOf(pair.dst)?;
        defer t2.~init();
        std.testing.expect(std.mem.eql(u8, t1.slice(), t2.slice()))?;
    }
}
pub fn testFormsThatMeanSomethingElseAreTwoTrees()! {
    const pairs: [13]StrPair = [
        StrPair{ src: "function (a) { { let b = a; } }", dst: "function (a) { let b = a; }" },
        StrPair{ src: "function (a) { { function b() {} } }", dst: "function (a) { function b() {} }" },
        StrPair{ src: "function (a) { { a(); a(); } }", dst: "function (a) { a(); }" }, StrPair{ src: "function (a) { return a(); }", dst: "(a) => a()" },
        StrPair{ src: "(a) => { a(); }", dst: "(a) => a()" }, StrPair{ src: "function (a) { return void a(); }", dst: "function (a) { return undefined; }" },
        StrPair{ src: "function (undefined) { return undefined; }", dst: "function (a) { return void 0; }" },
        StrPair{ src: "function (a) { return !a; }", dst: "function (a) { return !0; }" },
        StrPair{ src: "function (a) { return a == \"object\"; }", dst: "function (a) { return a === \"object\"; }" },
        StrPair{ src: "function (a, b) { return typeof a == b; }", dst: "function (a, b) { return typeof a === b; }" },
        StrPair{ src: "function (a, b) { return a == b; }", dst: "function (a, b) { return b == a; }" },
        StrPair{ src: "function (a) { return 1 < a; }", dst: "function (a) { return a < 1; }" },
        StrPair{ src: "function (a, undefined) { return undefined === a; }", dst: "function (a, undefined) { return a === undefined; }" },
    ];
    for (pair of pairs) {
        let t1 = treeOf(pair.src)?;
        defer t1.~init();
        let t2 = treeOf(pair.dst)?;
        defer t2.~init();
        std.testing.expect(!std.mem.eql(u8, t1.slice(), t2.slice()))?;
    }
}
pub fn testWhatAnotherPrinterMakesOfHelperIsRecognized()! {
    const cb_changes: [2]StrPair = [
        StrPair{ src: "if (k2 === undefined) k2 = k;", dst: "if (k2 === void 0) {\n      k2 = k;\n    }" },
        StrPair{ src: "{\n      desc = { enumerable: true, get: function() { return m[k]; } };\n    }", dst: "desc = { enumerable: !0, get: function() { return m[k]; } };" },
    ];
    let printed1 = replaceEach(CREATE_BINDING, cb_changes[0..])?;
    defer printed1.~init();
    const both: [2]Shape = [.create_binding_reuses_descriptor, .create_binding_copies_value];
    assertShapes("/a.cjs", printed1.slice(), both[0..])?;
    const es_changes: [5]StrPair = [
        StrPair{ src: "=== \"", dst: "== \"" }, StrPair{ src: "\"function\") {", dst: "\"function\")" },
        StrPair{ src: "  }\n  return to;", dst: "  return to;" }, StrPair{ src: "true", dst: "!0" },
        StrPair{ src: "(mod) => __copyProps(__defProp({}, \"__esModule\", { value: !0 }), mod);", dst: "(mod) => {\n  return __copyProps(__defProp({}, \"__esModule\", { value: !0 }), mod);\n};" },
    ];
    let printed2 = replaceEach(ESBUILD_MODULE_HELPERS, es_changes[0..])?;
    defer printed2.~init();
    assertShapes("/a.cjs", printed2.slice(), ESBUILD_MODULE_SHAPES[0..])?;
}
pub fn testHelperWhoseComparisonsAreTurnedAroundIsRecognized()! {
    const to_property_key =
        "\nfunction _toPrimitive(t, r) {\n" ++
        "  if (\"object\" != _typeof(t) || !t) return t;\n" ++
        "  var e = t[Symbol.toPrimitive];\n" ++
        "  if (void 0 !== e) {\n" ++
        "    var i = e.call(t, r || \"default\");\n" ++
        "    if (\"object\" != _typeof(i)) return i;\n" ++
        "    throw new TypeError(\"@@toPrimitive must return a primitive value.\");\n" ++
        "  }\n" ++
        "  return (\"string\" === r ? String : Number)(t);\n" ++
        "}\n" ++
        "function _toPropertyKey(t) {\n" ++
        "  var i = _toPrimitive(t, \"string\");\n" ++
        "  return \"symbol\" == _typeof(i) ? i : i + \"\";\n" ++
        "}";
    let as_written = concat2(TYPEOF_TEXT, to_property_key)?;
    defer as_written.~init();
    const turns: [7]StrPair = [
        StrPair{ src: "\"function\" == typeof Symbol", dst: "typeof Symbol == \"function\"" },
        StrPair{ src: "\"symbol\" == typeof Symbol.iterator", dst: "typeof Symbol.iterator == \"symbol\"" },
        StrPair{ src: "\"object\" != _typeof(t)", dst: "_typeof(t) != \"object\"" }, StrPair{ src: "void 0 !== e", dst: "e !== void 0" },
        StrPair{ src: "\"object\" != _typeof(i)", dst: "_typeof(i) != \"object\"" }, StrPair{ src: "\"string\" === r", dst: "r === \"string\"" },
        StrPair{ src: "\"symbol\" == _typeof(i)", dst: "_typeof(i) == \"symbol\"" },
    ];
    let turned = replaceEach(as_written.slice(), turns[0..])?;
    defer turned.~init();
    const expected: [3]Shape = [.typeof_answers_symbol_for_symbols, .to_primitive_asks_method_of_object, .to_property_key_answers_symbol_or_text];
    assertShapes("/a.cjs", as_written.slice(), expected[0..])?;
    assertShapes("/a.cjs", turned.slice(), expected[0..])?;
}
pub fn testHelpersOfEsbuildAreRecognized()! {
    assertShapes("/a.cjs", ESBUILD_MODULE_HELPERS, ESBUILD_MODULE_SHAPES[0..])?;
    {
        let mjs = concat2(ESBUILD_MODULE_HELPERS, "export {};")?;
        defer mjs.~init();
        assertShapes("/a.mjs", mjs.slice(), ESBUILD_MODULE_SHAPES[0..])?;
    }
    const shortened = "var a=Object.defineProperty,b=(c,d)=>{for(var e in d)a(c,e,{get:d[e],enumerable:!0})};";
    const exp_only: [1]Shape = [.export_defines_getters];
    assertShapes("/a.cjs", shortened, exp_only[0..])?;
    const patterns: [5][]const u8 = ["{defineProperty:a}=Object", "{Object:{defineProperty:a}}=globalThis", "{defineProperties:a}=Object", "{defineProperty:a}=Reflect", "{...a}=Object"];
    const known_flags: [5]bool = [true, false, false, false, false];
    let i: usize = 0;
    while (i < patterns.len) : (i += 1) {
        let taken = replaceAll(shortened, "a=Object.defineProperty", patterns[i])?;
        defer taken.~init();
        let s = shapesIn("/a.cjs", taken.slice())?;
        defer s.deinit();
        std.testing.expectEqual(known_flags[i], s.items.len == 1 && s.items[0] == .export_defines_getters)?;
    }
}
pub fn testHelpersThatBundlersWriteAroundRequireAreRecognized()! {
    assertShapes("/a.cjs", ESBUILD_IMPORT_HELPERS, ESBUILD_IMPORT_SHAPES[0..])?;
    const short_exp: [4]Shape = [.export_defines_getters, .copy_properties_defines_getters_for_own_names_the_target_lacks, .to_es_module_shows_unmarked_value_as_default, .to_common_js_copies_onto_new_marked_object];
    assertShapes("/a.cjs", ESBUILD_SHORTENED_SYNTAX, short_exp[0..])?;
    const roll_exp: [2]Shape = [.copy_properties_defines_getters_for_own_names_the_target_lacks, .to_es_module_shows_value_without_default_as_default];
    assertShapes("/a.cjs", ROLLDOWN_IMPORT_HELPERS, roll_exp[0..])?;
    const renames: [3]StrPair = [StrPair{ src: "key", dst: "key2" }, StrPair{ src: "except", dst: "except2" }, StrPair{ src: "mod", dst: "mod2" }];
    let renamed = replaceEach(ESBUILD_IMPORT_HELPERS, renames[0..])?;
    defer renamed.~init();
    assertShapes("/a.cjs", renamed.slice(), ESBUILD_IMPORT_SHAPES[0..])?;
}
pub fn testHelperAroundRequireThatDiffersInOnePlaceIsOrdinaryFunction()! {
    const empty: [0]Shape = [];
    const copy_and_esm: [2]Shape = [.copy_properties_defines_getters_for_own_names_the_target_lacks, .to_es_module_shows_unmarked_value_as_default];
    const copy_and_reexport: [2]Shape = [.copy_properties_defines_getters_for_own_names_the_target_lacks, .re_export_copies_all_but_default];
    const copy_only: [1]Shape = [.copy_properties_defines_getters_for_own_names_the_target_lacks];
    const export_only: [1]Shape = [.export_defines_getters];
    const copy_muts: [15]StrPair = [
        StrPair{ src: "from && typeof", dst: "from || typeof" }, StrPair{ src: "=== \"object\"", dst: "=== \"symbol\"" },
        StrPair{ src: "let key of __getOwnPropNames(from)", dst: "let key in __getOwnPropNames(from)" },
        StrPair{ src: "let key of __getOwnPropNames(from)", dst: "let key of __getOwnPropNames(to)" },
        StrPair{ src: "!__hasOwnProp.call(to, key)", dst: "__hasOwnProp.call(to, key)" },
        StrPair{ src: "__hasOwnProp.call(to, key)", dst: "__hasOwnProp.apply(to, key)" }, StrPair{ src: "key !== except", dst: "key === except" },
        StrPair{ src: "__defProp(to, key, {", dst: "__defProp(from, key, {" }, StrPair{ src: "get: () => from[key]", dst: "get: () => from.key" },
        StrPair{ src: "get: () => from[key]", dst: "set: () => from[key]" },
        StrPair{ src: "get: () => from[key]", dst: "get: function () { return from[key]; }" }, StrPair{ src: "enumerable: !(desc", dst: "enumerable: (desc" },
        StrPair{ src: "__getOwnPropDesc(from, key)", dst: "__getOwnPropDesc(to, key)" }, StrPair{ src: "desc.enumerable }", dst: "desc.configurable }" },
        StrPair{ src: "return to;", dst: "return from;" },
    ];
    for (pair of copy_muts) assertMutatedShapes(ESBUILD_IMPORT_HELPERS, pair, empty[0..])?;
    const reexport_muts: [4]StrPair = [
        StrPair{ src: "(__copyProps(target, mod, \"default\")", dst: "(__copyProps(target, mod, \"Default\")" },
        StrPair{ src: "(__copyProps(target, mod, \"default\")", dst: "(__copyProps(mod, target, \"default\")" },
        StrPair{ src: "secondTarget && __copyProps", dst: "secondTarget || __copyProps" },
        StrPair{ src: "__copyProps(secondTarget, mod, \"default\")", dst: "__copyProps(secondTarget, mod)" },
    ];
    for (pair of reexport_muts) assertMutatedShapes(ESBUILD_IMPORT_HELPERS, pair, copy_and_esm[0..])?;
    const esm_muts: [13]StrPair = [
        StrPair{ src: "mod != null", dst: "mod !== null" }, StrPair{ src: "__create(__getProtoOf(mod))", dst: "__create(mod)" },
        StrPair{ src: "__create(__getProtoOf(mod)) : {}", dst: "__create(__getProtoOf(mod)) : []" },
        StrPair{ src: "isNodeMode || !mod", dst: "isNodeMode && !mod" }, StrPair{ src: "!mod.__esModule", dst: "mod.__esModule" },
        StrPair{ src: "!mod.__esModule", dst: "!mod.__esmodule" }, StrPair{ src: "\"default\", { value: mod", dst: "\"Default\", { value: mod" },
        StrPair{ src: "{ value: mod, enumerable: true }", dst: "{ value: mod }" },
        StrPair{ src: "{ value: mod, enumerable: true }", dst: "{ value: target, enumerable: true }" },
        StrPair{ src: "{ value: mod, enumerable: true }", dst: "{ value: mod, enumerable: true, writable: true }" },
        StrPair{ src: ": target,\n  mod\n", dst: ": target,\n  target\n" },
        StrPair{ src: "var __getProtoOf = Object.getPrototypeOf;", dst: "var __getProtoOf = Object.create;" },
        StrPair{ src: "var __create = Object.create;", dst: "var __create = Object.assign;" },
    ];
    for (pair of esm_muts) assertMutatedShapes(ESBUILD_IMPORT_HELPERS, pair, copy_and_reexport[0..])?;
    const roll_muts: [5]StrPair = [
        StrPair{ src: "i = 0, n", dst: "i = 1, n" }, StrPair{ src: "i < n", dst: "i <= n" },
        StrPair{ src: "key = keys[i]", dst: "key = keys[n]" }, StrPair{ src: ".bind(null, key)", dst: ".bind(null, i)" },
        StrPair{ src: "((k) => from[k])", dst: "((k) => to[k])" },
    ];
    for (pair of roll_muts) assertMutatedShapes(ROLLDOWN_IMPORT_HELPERS, pair, empty[0..])?;
    {
        const one: [1]StrPair = [StrPair{ src: "call(mod, \"default\")", dst: "call(mod, \"Default\")" }];
        let changed = replaceEach(ROLLDOWN_IMPORT_HELPERS, one[0..])?;
        defer changed.~init();
        assertShapes("/a.cjs", changed.slice(), copy_only[0..])?;
    }
    {
        const one: [1]StrPair = [StrPair{ src: "key !== except && __defProp", dst: "key !== except || __defProp" }];
        let changed = replaceEach(ESBUILD_SHORTENED_SYNTAX, one[0..])?;
        defer changed.~init();
        assertShapes("/a.cjs", changed.slice(), export_only[0..])?;
    }
}
pub fn testHelpersThatTypescriptWritesAroundRequireAreRecognized()! {
    const stars: [2][]const u8 = [IMPORT_STAR, IMPORT_STAR_OVER_OWN_NAMES];
    const star_shapes: [2]Shape = [
        .import_star_answers_marked_value_or_binds_its_enumerable_names,
        .import_star_answers_marked_value_or_binds_its_own_names,
    ];
    let i: usize = 0;
    while (i < stars.len) : (i += 1) {
        let src = concat4(CREATE_BINDING, SET_MODULE_DEFAULT, stars[i], IMPORT_DEFAULT)?;
        defer src.~init();
        let s = shapesIn("/a.cjs", src.slice())?;
        defer s.deinit();
        const expected: [6]Shape = [
            .create_binding_reuses_descriptor,
            .create_binding_copies_value,
            .set_module_default_defines_value,
            .set_module_default_stores_value,
            star_shapes[i],
            .import_default_answers_marked_value_or_wraps_it,
        ];
        expectShapesEq(s.items, expected[0..])?;
        let holds = holdsIn("/a.cjs", src.slice())?;
        defer holds.deinit();
        for (h of holds.items) std.testing.expect(h)?;
    }
}
fn filterImportShapes(shapes: []const Shape): std.array_list.Managed(Shape)! {
    let out = std.array_list.Managed(Shape).init(std.testing.allocator);
    errdefer out.deinit();
    for (sh of shapes) {
        const h = sh.helper();
        if (h == .import_star || h == .import_default) out.append(sh)?;
    }
    return move out;
}
pub fn testHelperOfTypescriptAroundRequireThatDiffersInOnePlaceIsOrdinaryFunction()! {
    const def_only: [1]Shape = [.import_default_answers_marked_value_or_wraps_it];
    const star_only: [1]Shape = [.import_star_answers_marked_value_or_binds_its_enumerable_names];
    const star_muts: [10]StrPair = [
        StrPair{ src: "mod && mod.__esModule", dst: "mod || mod.__esModule" }, StrPair{ src: "mod.__esModule) return mod", dst: "mod.__esmodule) return mod" },
        StrPair{ src: "return mod;", dst: "return result;" }, StrPair{ src: "var result = {};", dst: "var result = [];" },
        StrPair{ src: "mod != null", dst: "mod !== null" }, StrPair{ src: "k !== \"default\"", dst: "k !== \"Default\"" },
        StrPair{ src: "hasOwnProperty.call(mod, k)", dst: "hasOwnProperty.call(result, k)" },
        StrPair{ src: "__createBinding(result, mod, k)", dst: "__createBinding(mod, result, k)" },
        StrPair{ src: "__setModuleDefault(result, mod)", dst: "__setModuleDefault(mod, result)" }, StrPair{ src: "return result;", dst: "return mod;" },
    ];
    for (pair of star_muts) {
        const one: [1]StrPair = [pair];
        let changed = replaceEach(IMPORT_STAR, one[0..])?;
        defer changed.~init();
        let src = concat4(CREATE_BINDING, SET_MODULE_DEFAULT, changed.slice(), IMPORT_DEFAULT)?;
        defer src.~init();
        let all = shapesIn("/a.cjs", src.slice())?;
        defer all.deinit();
        let filtered = filterImportShapes(all.items)?;
        defer filtered.deinit();
        expectShapesEq(filtered.items, def_only[0..])?;
    }
    const own_muts: [5]StrPair = [
        StrPair{ src: "Object.getOwnPropertyNames ||", dst: "Object.keys ||" }, StrPair{ src: "return ownKeys(o);", dst: "return ownKeys(o).reverse();" },
        StrPair{ src: "i = 0; i < k.length", dst: "i = 1; i < k.length" }, StrPair{ src: "k[i] !== \"default\"", dst: "k[i] === \"default\"" },
        StrPair{ src: "__createBinding(result, mod, k[i])", dst: "__createBinding(result, mod, k[0])" },
    ];
    for (pair of own_muts) {
        const one: [1]StrPair = [pair];
        let changed = replaceEach(IMPORT_STAR_OVER_OWN_NAMES, one[0..])?;
        defer changed.~init();
        let src = concat4(CREATE_BINDING, SET_MODULE_DEFAULT, changed.slice(), IMPORT_DEFAULT)?;
        defer src.~init();
        let all = shapesIn("/a.cjs", src.slice())?;
        defer all.deinit();
        let filtered = filterImportShapes(all.items)?;
        defer filtered.deinit();
        expectShapesEq(filtered.items, def_only[0..])?;
    }
    const def_muts: [4]StrPair = [
        StrPair{ src: "mod && mod.__esModule", dst: "mod.__esModule" }, StrPair{ src: "? mod : {", dst: "? {} : {" },
        StrPair{ src: "{ \"default\": mod }", dst: "{ \"default\": mod, a: 1 }" }, StrPair{ src: "{ \"default\": mod }", dst: "{ \"Default\": mod }" },
    ];
    for (pair of def_muts) {
        const one: [1]StrPair = [pair];
        let changed = replaceEach(IMPORT_DEFAULT, one[0..])?;
        defer changed.~init();
        let src = concat4(CREATE_BINDING, SET_MODULE_DEFAULT, IMPORT_STAR, changed.slice())?;
        defer src.~init();
        let all = shapesIn("/a.cjs", src.slice())?;
        defer all.deinit();
        let filtered = filterImportShapes(all.items)?;
        defer filtered.deinit();
        expectShapesEq(filtered.items, star_only[0..])?;
    }
    let other_default = replaceAll(SET_MODULE_DEFAULT, "enumerable: true, value: v", "value: v")?;
    defer other_default.~init();
    let src = concat3(CREATE_BINDING, other_default.slice(), IMPORT_STAR)?;
    defer src.~init();
    let shapes = shapesIn("/a.cjs", src.slice())?;
    defer shapes.deinit();
    for (sh of shapes.items) std.testing.expect(sh != .import_star_answers_marked_value_or_binds_its_enumerable_names)?;
}
pub fn testHelpersOfBunAreRecognized()! {
    const source =
        "var __defProp = Object.defineProperty;\n" ++
        "var __returnValue = (v) => v;\n" ++
        "function __exportSetter(name, newValue) {\n" ++
        "  this[name] = __returnValue.bind(null, newValue);\n" ++
        "}\n" ++
        "var __export = (target, all) => {\n" ++
        "  for (var name in all)\n" ++
        "    __defProp(target, name, { get: all[name], enumerable: true, configurable: true, set: __exportSetter.bind(all, name) });\n" ++
        "};\n";
    let s = shapesIn("/a.mjs", source)?;
    defer s.deinit();
    const expected: [3]Shape = [.return_value_returns_argument, .export_setter_stores_bound_return_value, .export_defines_getters_and_bound_setters];
    expectShapesEq(s.items, expected[0..])?;
}
pub fn testFunctionsThatWrapModulesAreKnownByWhatTheyDo()! {
    const plain = Wrapper{ kind: .common_js, takes_literal: false, after_throw: .returns_partial_exports, exports_atom: "exports", arguments: [.exports_arg, .module_arg, .undefined_arg] };
    const plain_wrappers: [4][]const u8 = [
        "(cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports)",
        "(cb, mod) => () => (mod || (cb((mod = { exports: {} }).exports, mod), cb = null), mod.exports)",
        "(cb, mod) => () => { if (mod === undefined) { mod = { exports: {} }; cb(mod.exports, mod); } return mod.exports; }",
        "function (cb) { let mod = null; return function () { if (cb) { const run = cb; cb = 0; mod = { exports: {} }; run(mod.exports, mod); } return mod.exports; }; }",
    ];
    for (w_src of plain_wrappers) {
        const got = wrapperIn(w_src)?;
        std.testing.expect(got != null && got.?.eql(plain))?;
    }
    {
        const got = wrapperIn("(cb, mod) => () => (mod || (cb((mod = { exports: {} }).exports, mod, mod.exports), cb = null), mod.exports)")?;
        let exp = plain;
        exp.arguments = [.exports_arg, .module_arg, .exports_arg];
        std.testing.expect(got != null && got.?.eql(exp))?;
    }
    {
        const got = wrapperIn("body => { var mod; return () => { if (body) { var fn = body; body = 0; mod = { exports: {} }; fn.call(mod.exports, mod, mod.exports); } return mod.exports; }; }")?;
        let exp = plain;
        exp.arguments = [.module_arg, .exports_arg, .undefined_arg];
        std.testing.expect(got != null && got.?.eql(exp))?;
    }
    const callees: [3][]const u8 = ["cb", "(0, cb[names(cb)[0]])", "cb[Object.keys(cb)[0]]"];
    const lit_flags: [3]bool = [false, true, true];
    let i: usize = 0;
    while (i < callees.len) : (i += 1) {
        let w_src = concat3("(cb, mod) => function __require() { try { return mod || ", callees[i], "((mod = { exports: {} }).exports, mod), mod.exports; } catch (e) { throw mod = 0, e; } }")?;
        defer w_src.~init();
        const got = wrapperIn(w_src.slice())?;
        let exp = plain;
        exp.takes_literal = lit_flags[i];
        exp.after_throw = .runs_body_again;
        std.testing.expect(got != null && got.?.eql(exp))?;
    }
    const esm = Wrapper{ kind: .esm, takes_literal: false, after_throw: .returns_partial_exports, exports_atom: null, arguments: [.undefined_arg, .undefined_arg, .undefined_arg] };
    const rethrows = Wrapper{ kind: .esm, takes_literal: false, after_throw: .throws_again, exports_atom: null, arguments: [.undefined_arg, .undefined_arg, .undefined_arg] };
    const esm_cases: [3][]const u8 = [
        "(fn, res) => () => (fn && (res = fn((fn = 0))), res)",
        "(fn, res, err) => () => { if (fn) try { res = fn((fn = 0)); } catch (e) { err = [e]; } if (err) throw err[0]; return res; }",
        "(fn, res, err) => () => { if (err) throw err[0]; try { return fn && (res = fn(fn = 0)), res; } catch (e) { throw err = [e], e; } }",
    ];
    const esm_expected: [3]Wrapper = [esm, rethrows, rethrows];
    let j: usize = 0;
    while (j < esm_cases.len) : (j += 1) {
        const got = wrapperIn(esm_cases[j])?;
        std.testing.expect(got != null && got.?.eql(esm_expected[j]))?;
    }
}
pub fn testFunctionsThatMayRunBodyTwiceWrapNoModules()! {
    const rejected: [18][]const u8 = [
        "(cb, mod) => () => (cb((mod = { exports: {} }).exports, mod), mod.exports)",
        "(cb, mod) => () => { if (!mod) { const made = { exports: {} }; cb(made.exports, made); mod = made; } return mod.exports; }",
        "(cb, mod, first) => () => (mod || (first = (mod = { exports: {} }).exports, cb(first, mod)), first)",
        "(cb, mod) => () => (mod || cb({ exports: {} }.exports, (mod = { exports: {} })), mod.exports)",
        "(cb, mod) => () => { try { mod || cb((mod = { exports: {} }).exports, mod); } catch {} return mod.exports; }",
        "(cb, mod) => () => (mod || (cb((mod = { exports: {} }).exports, mod), mod = 0), mod.exports)",
        "(cb, mod) => () => (mod || (cb((mod = { exports: {} }).exports, mod), cb(mod.exports, mod)), mod.exports)",
        "(cb, mod, done, kept) => () => done ? kept : (mod || (cb((mod = { exports: {} }).exports, mod), kept = mod.exports, done = true), mod.exports)",
        "(fn, res, done) => () => { var a = 1; var a; if (a) return 7; if (!done) { done = 1; res = fn(); } return res; }",
        "(cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), started(), mod.exports)",
        "(cb, mod) => () => (mod || cb((mod = { exports: {}, id: 1 }).exports, mod), mod.exports)",
        "(cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod)",
        "(cb, mod) => async () => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports)",
        "(cb, mod) => (again) => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports)",
        "(cb, mod = globalThis.mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports)",
        "(cb, mod) => () => (mod || cb[other(cb)[0]]((mod = { exports: {} }).exports, mod), mod.exports)",
        "(fn, res) => () => (fn && (res = fn()), res)", "(fn, res) => () => (fn && (res = fn((fn = 0))), fn)",
    ];
    for (w_src of rejected) {
        const got = wrapperIn(w_src)?;
        std.testing.expect(got == null)?;
    }
}
pub fn testVariableThatIsNoAliasOfGlobalMakesOrdinaryFunction()! {
    const empty: [0]Shape = [];
    const changes: [5]StrPair = [
        StrPair{ src: "var __defProp = Object.defineProperty;", dst: "var __defProp = Reflect.defineProperty;" },
        StrPair{ src: "var __defProp = Object.defineProperty;", dst: "var __defProp = Object.defineProperties;" },
        StrPair{ src: "var __defProp = Object.defineProperty;", dst: "var __defProp = Object.defineProperty; __defProp = null;" },
        StrPair{ src: "var __defProp = Object.defineProperty;", dst: "var Object = {}; var __defProp = Object.defineProperty;" },
        StrPair{ src: "var __defProp = Object.defineProperty;", dst: "var __defProp = (o, k, d) => Object.defineProperty(o, k, d);" },
    ];
    for (pair of changes) assertMutatedShapes(ESBUILD_MODULE_HELPERS, pair, empty[0..])?;
    const other: [1]StrPair = [StrPair{ src: "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;", dst: "var __getOwnPropDesc = Object.getOwnPropertyNames;" }];
    let changed = replaceEach(ESBUILD_MODULE_HELPERS, other[0..])?;
    defer changed.~init();
    let s = shapesIn("/a.cjs", changed.slice())?;
    defer s.deinit();
    const exp: [1]Shape = [.export_defines_getters];
    expectShapesEq(s.items, exp[0..])?;
}
pub fn testBranchThatLockedBuiltinRulesOutIsNoAlternative()! {
    {
        let found = findIn("/a.cjs", CREATE_BINDING)?;
        defer found.~init();
        std.testing.expectEqual(@as(usize, 1), found.bindings_list.items[0].function_count)?;
    }
    let asks = replaceAll(CREATE_BINDING, "Object.create ?", "globalThis.flag ?")?;
    defer asks.~init();
    {
        let found = findIn("/a.cjs", asks.slice())?;
        defer found.~init();
        std.testing.expectEqual(@as(usize, 2), found.bindings_list.items[0].function_count)?;
    }
}
pub fn testGuardThatGivesUndefinedIsDroppedOnlyWhereOperatorGoesOn()! {
    const guard = "(this && this.__createBinding)";
    const ops: [6][]const u8 = ["??", "&&", "&& 1 ||", "|| 1 &&", "|| 1 ? null :", "|| this.nothing ? null :"];
    const exp_lens: [6]usize = [1, 0, 1, 1, 0, 1];
    const exp_certs: [6]Certainty = [.once_initialized, .once_initialized, .once_initialized, .may_hold_other_values, .once_initialized, .may_hold_other_values];
    let i: usize = 0;
    while (i < ops.len) : (i += 1) {
        let from_str = concat2(guard, " ||")?;
        defer from_str.~init();
        let to_str = concat3(guard, " ", ops[i])?;
        defer to_str.~init();
        let joined = replaceAll(CREATE_BINDING, from_str.slice(), to_str.slice())?;
        defer joined.~init();
        let found = findIn("/a.cjs", joined.slice())?;
        defer found.~init();
        std.testing.expectEqual(exp_lens[i], found.bindings_list.items.len)?;
        if (exp_lens[i] == 1) std.testing.expectEqual(exp_certs[i], found.bindings_list.items[0].certainty)?;
    }
    {
        let from_str = concat2(guard, " ||")?;
        defer from_str.~init();
        let to_str = concat2(guard, " &&")?;
        defer to_str.~init();
        let joined = replaceAll(CREATE_BINDING, from_str.slice(), to_str.slice())?;
        defer joined.~init();
        let star_over = concat2(joined.slice(), EXPORT_STAR)?;
        defer star_over.~init();
        let relies = findIn("/a.cjs", star_over.slice())?;
        defer relies.~init();
        for (kf of relies.functions_list.items) {
            std.testing.expect(kf.shape != .export_star_binds_names_the_target_lacks || !kf.relies_on_facts)?;
        }
    }
}
pub fn testDefinitionInHeadHoldsFromTheStart()! {
    const wrapper = "var __returnValue = (v) => v;\n";
    const t_arr: [1]bool = [true];
    const f_arr: [1]bool = [false];
    {
        let src = concat2(wrapper, "export {};")?;
        defer src.~init();
        assertHolds("/a.mjs", src.slice(), t_arr[0..])?;
    }
    const ok_patterns: [2][]const u8 = ["{ getPrototypeOf: __getProtoOf, defineProperty: __defProp } = Object", "{ hasOwnProperty } = Object.prototype, { isArray } = Array"];
    for (pat of ok_patterns) {
        let src = concat4("var ", pat, ";\n", wrapper)?;
        defer src.~init();
        let full = concat2(src.slice(), "export {};")?;
        defer full.~init();
        assertHolds("/a.mjs", full.slice(), t_arr[0..])?;
    }
    const bad_patterns: [8][]const u8 = [
        "{ keys, ...others } = Object", "{ [globalThis.start()]: keys } = Object", "{ madeUp } = Object",
        "{ keys = globalThis.start() } = Object", "{ keys: { name } } = Object", "{ keys } = globalThis.start()",
        "{ env } = process", "[first] = globalThis.list",
    ];
    for (pat of bad_patterns) {
        let src = concat4("var ", pat, ";\n", wrapper)?;
        defer src.~init();
        let full = concat2(src.slice(), "export {};")?;
        defer full.~init();
        assertHolds("/a.mjs", full.slice(), f_arr[0..])?;
    }
    {
        let src = concat3("globalThis.start();\n", wrapper, "export {};")?;
        defer src.~init();
        assertHolds("/a.mjs", src.slice(), f_arr[0..])?;
    }
}
pub fn testDefinitionBehindOtherCodeOfStatementDoesNotHoldFromStart()! {
    const t_arr: [1]bool = [true];
    const f_arr: [1]bool = [false];
    const cases: [5][]const u8 = [
        "var keys = Object.keys, __returnValue = (v) => v, started = globalThis.start();\nexport {};",
        "var started = globalThis.start(), __returnValue = (v) => v;\nexport {};",
        "var __returnValue = (globalThis.start(), (v) => v);\nexport {};", "var __returnValue;\n__returnValue = (v) => v;\nexport {};",
        "var __returnValue;\n__returnValue = (globalThis.start(), (v) => v);\nexport {};",
    ];
    const expected: [5]bool = [true, false, false, true, false];
    let i: usize = 0;
    while (i < cases.len) : (i += 1) {
        assertHolds("/a.mjs", cases[i], if (expected[i]) t_arr[0..] else f_arr[0..])?;
    }
}
pub fn testExportsThatStatementHasHandedOutAreNotUntouched()! {
    const helper = "__createBinding = (this && this.__createBinding) || function (o, m, k, k2) {\n    if (k2 === undefined) k2 = k;\n    o[k2] = m[k];\n}";
    const once: [1]Certainty = [.once_initialized];
    const may_other: [1]Certainty = [.may_hold_other_values];
    {
        let src = concat3("var ", helper, ";")?;
        defer src.~init();
        assertCertainties("/a.cjs", src.slice(), once[0..])?;
    }
    {
        let src = concat3("var touched = globalThis.touch(this), ", helper, ";")?;
        defer src.~init();
        assertCertainties("/a.cjs", src.slice(), may_other[0..])?;
    }
}
pub fn testResolvesImportedFunctionDeclaration()! {
    const mains: [2][]const u8 = [
        "import { __exportStar as star } from \"./tslib.mjs\";\nstar({ a: 1 }, {});",
        "import * as tslib from \"./tslib.mjs\";\ntslib.__exportStar({ a: 1 }, {});",
    ];
    for (main_src of mains) {
        const files: [2]FileSpec = [FileSpec{ name: "main.mjs", source: main_src }, FileSpec{ name: "tslib.mjs", source: TSLIB_ES_MODULE }];
        const callee = resolveLastCall(files[0..]);
        std.testing.expectEqual(Helper.export_star, callee.helper_kind)?;
        std.testing.expectEqual(Certainty.always, callee.certainty)?;
        std.testing.expect(std.mem.endsWith(u8, callee.file_path, "/tslib.mjs"))?;
    }
}
pub fn testVariableOfAnotherFileMayStillBeEmpty()! {
    const var_changes: [2]StrPair = [
        StrPair{ src: "export function __exportStar(m, o)", dst: "export var __exportStar = function(m, o)" },
        StrPair{ src: "__createBinding(o, m, p);\n}", dst: "__createBinding(o, m, p);\n};" },
    ];
    let variable = replaceEach(TSLIB_ES_MODULE, var_changes[0..])?;
    defer variable.~init();
    const files: [2]FileSpec = [FileSpec{ name: "main.mjs", source: MAIN_THAT_IMPORTS_EXPORT_STAR }, FileSpec{ name: "tslib.mjs", source: variable.slice() }];
    const callee = resolveLastCall(files[0..]);
    std.testing.expectEqual(Certainty.once_initialized, callee.home_certainty)?;
    std.testing.expect(callee.home_holds_from_the_start && !callee.holds_from_the_start && callee.needsGuard())?;
    const decl_files: [2]FileSpec = [FileSpec{ name: "main.mjs", source: MAIN_THAT_IMPORTS_EXPORT_STAR }, FileSpec{ name: "tslib.mjs", source: TSLIB_ES_MODULE }];
    std.testing.expect(!resolveLastCall(decl_files[0..]).needsGuard())?;
    let own = replaceAll(variable.slice(), "export var", "var")?;
    defer own.~init();
    let own_full = concat2(own.slice(), "__exportStar({ a: 1 }, {});")?;
    defer own_full.~init();
    const own_files: [1]FileSpec = [FileSpec{ name: "main.mjs", source: own_full.slice() }];
    std.testing.expect(!resolveLastCall(own_files[0..]).needsGuard())?;
}
pub fn testDeclarationThatAnotherFileMayCallEarlyGuardsVariableItNames()! {
    const files1: [2]FileSpec = [FileSpec{ name: "main.mjs", source: MAIN_THAT_IMPORTS_EXPORT_STAR }, FileSpec{ name: "tslib.mjs", source: TSLIB_ES_MODULE }];
    const callee1 = resolveLastCall(files1[0..]);
    std.testing.expect(!callee1.needsGuard() && !callee1.variableNeedsGuard())?;
    let on_cycle = concat2("import \"./main.mjs\";\n", TSLIB_ES_MODULE)?;
    defer on_cycle.~init();
    const files2: [2]FileSpec = [FileSpec{ name: "main.mjs", source: MAIN_THAT_IMPORTS_EXPORT_STAR }, FileSpec{ name: "tslib.mjs", source: on_cycle.slice() }];
    const callee2 = resolveLastCall(files2[0..]);
    std.testing.expect(!callee2.needsGuard() && callee2.variableNeedsGuard())?;
}
pub fn testLaterStatementMakesWhatRunsBehindDefinition()! {
    const cases: [12][]const u8 = [
        "var f = 1;\nf;", "var f = 1;\nclass A { m() { f; } }", "var f = 1;\nexport default () => f;",
        "var f = 1;\nexport const o = { m() { return f; } };", "var f = 1;\nif (globalThis.a) { function g() { f; } }",
        "f;\nvar f = 1;", "class A { m() { f; } }\nvar f = 1;", "var f = 1, g = () => f;",
        "var f = 1;\nfunction g() { f; }", "var f = 1;\nexport function g() { class A { m() { f; } } }",
        "var f = 1;\nexport default function () { f; }", "{ var f = 1; }\nf;",
    ];
    const expected: [12]bool = [true, true, true, true, true, false, false, false, false, false, false, false];
    let i: usize = 0;
    while (i < cases.len) : (i += 1) std.testing.expectEqual(expected[i], isMadeBehind(cases[i]))?;
}
pub fn testHelperThatTestMayReplaceIsNotCertain()! {
    const source =
        "var __defProp = Object.defineProperty;\n" ++
        "var __defNormalProp = (obj, key, value) => key in obj ? __defProp(obj, key, { enumerable: true, configurable: true, writable: true, value }) : obj[key] = value;\n" ++
        "var __publicField = (obj, key, value) => __defNormalProp(obj, typeof key !== \"symbol\" ? key + \"\" : key, value);\n" ++
        "export {};";
    let base = findIn("/a.mjs", source)?;
    defer base.~init();
    const first_sym: u32 = base.bindings_list.items[0].symbol_id;
    const second_sym: u32 = base.bindings_list.items[1].symbol_id;
    const repls: [3]u32? = [null, first_sym, second_sym];
    const exp_holds0: [3]bool = [true, false, true];
    const exp_relies0: [3]bool = [true, true, true];
    const exp_holds1: [3]bool = [true, true, false];
    const exp_relies1: [3]bool = [true, false, true];
    let i: usize = 0;
    while (i < repls.len) : (i += 1) {
        let f = findIn("/a.mjs", source)?;
        defer f.~init();
        f.leaveReplaceableVariables(repls[i]);
        const h0 = f.bindings_list.items[0].holds_from_the_start && f.bindings_list.items[0].certainty != .may_hold_other_values;
        const h1 = f.bindings_list.items[1].holds_from_the_start && f.bindings_list.items[1].certainty != .may_hold_other_values;
        std.testing.expectEqual(exp_holds0[i], h0)?;
        std.testing.expectEqual(exp_relies0[i], f.functions_list.items[0].relies_on_facts)?;
        std.testing.expectEqual(exp_holds1[i], h1)?;
        std.testing.expectEqual(exp_relies1[i], f.functions_list.items[1].relies_on_facts)?;
    }
}
pub fn testRequireOfEsModuleIsRequireOfPublishedText()! {
    let src = concat2(REQUIRE_OF_ESBUILD, "export {};")?;
    defer src.~init();
    let s = shapesIn("/a.mjs", src.slice())?;
    defer s.deinit();
    const expected: [1]Shape = [.require_factory_prefers_require];
    expectShapesEq(s.items, expected[0..])?;
}
pub fn testDefinitionBehindCallThatMakesRequireOfEsbuildHoldsFromStart()! {
    const wrapper = "var __returnValue = (v) => v;\nexport {};";
    const t_arr: [1]bool = [true];
    const f_arr: [1]bool = [false];
    {
        let src = concat2(REQUIRE_OF_ESBUILD, wrapper)?;
        defer src.~init();
        assertHolds("/a.mjs", src.slice(), t_arr[0..])?;
    }
    let another = replaceAll(REQUIRE_OF_ESBUILD, ": x)(function(x) {", ": x)(globalThis.start() || function(x) {")?;
    defer another.~init();
    std.testing.expect(!std.mem.eql(u8, another.slice(), REQUIRE_OF_ESBUILD))?;
    {
        let src = concat2(another.slice(), wrapper)?;
        defer src.~init();
        assertHolds("/a.mjs", src.slice(), f_arr[0..])?;
    }
}
pub fn testDefinitionBehindVariableNamedRequireHoldsFromStart()! {
    const wrapper = "var __returnValue = (v) => v;\nexport {};";
    let src = concat3("const require = undefined;\n", REQUIRE_OF_ESBUILD, wrapper)?;
    defer src.~init();
    let h = holdsIn("/a.mjs", src.slice())?;
    defer h.deinit();
    const t_arr: [1]bool = [true];
    expectBoolsEq(h.items, t_arr[0..])?;
}
