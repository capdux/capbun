// Source: bun-v1.5.0 src/aot/lower/function.rs | Eco: decouple

pub import body from "./function/body.cp";
pub import closures from "./function/closures.cp";
pub import header from "./function/header.cp";
pub import original_asked_for from "./function/original_asked_for.cp";
pub import text from "./function/text.cp";
pub import text_of_heads from "./function/text_of_heads.cp";
pub import text_of_jsx from "./function/text_of_jsx.cp";
pub import text_read_back from "./function/text_read_back.cp";
pub import text_replaced_by_bundling from "./function/text_replaced_by_bundling.cp";
pub import this_mod from "./function/this.cp";
import ir_ids from "../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;

pub const create_header = header.create_header;
pub const declare_source_function = header.declare_source_function;
pub const declare_source_function_with = header.declare_source_function_with;
pub const create_header_of_copy = header.create_header_of_copy;
pub const create_header_of_missing_function = header.create_header_of_missing_function;
pub const end_of_function = header.end_of_function;
pub const ConstsOfPrefixes = original_asked_for.ConstsOfPrefixes;
pub const StatementsThatNest = original_asked_for.StatementsThatNest;
pub const ValuesThatConstsWereFollowedTo = original_asked_for.ValuesThatConstsWereFollowedTo;
pub const print_number = text.print_number;
pub const print_string = text.print_string;

pub struct EntryArguments {
    receiver: ValueId? = null,
    new_target: ValueId? = null,
    parameters: []const ValueId = [],
}
