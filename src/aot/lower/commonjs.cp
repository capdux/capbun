// Source: bun-v1.5.0 src/aot/lower/commonjs.rs | Eco: decouple

pub import body from "./commonjs/body.cp";
pub import exports from "./commonjs/exports.cp";
pub import path_comparisons from "./commonjs/path_comparisons.cp";
pub import variables from "./commonjs/variables.cp";

pub const emit_module_value = exports.emit_module_value;
pub const is_erased = exports.is_erased;
pub const lower_export_reference = exports.lower_export_reference;
pub const PathComparison = path_comparisons.PathComparison;
pub const BodyForm = variables.BodyForm;
pub const CommonJsState = variables.CommonJsState;
pub const SharedState = variables.SharedState;
pub const WrapperSlots = variables.WrapperSlots;
pub const find_wrapper_path = variables.find_wrapper_path;
pub const keeps_first_exports = variables.keeps_first_exports;
pub const keeps_wrapper = variables.keeps_wrapper;
pub const path_variable_key = variables.path_variable_key;
pub const prepare = variables.prepare;
pub const runs_within_file_body = variables.runs_within_file_body;
pub const undeclared_wrapper_parameters = variables.undeclared_wrapper_parameters;
pub const variables_seen_by_direct_eval = variables.variables_seen_by_direct_eval;
pub const wrapper_parameter_index = variables.wrapper_parameter_index;
