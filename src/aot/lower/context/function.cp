// Source: bun-v1.5.0 src/aot/lower/context/function.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_builder from "../../ir/builder.cp";
import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const FunctionBuilder = ir_builder.FunctionBuilder;
pub const DeclaredType = ir_declared.DeclaredType;
pub const BlockFrequency = ir_gen.BlockFrequency;
pub const ECMAMode = ir_gen.ECMAMode;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const BlockId = ir_ids.BlockId;
pub const FunctionId = ir_ids.FunctionId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const Type = ir_types.Type;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const Atom = u32;
pub const Handler = u32;
pub const HandlerRole = u8;

pub struct AssignedOperand {
    symbol: SymbolId,
    value: ValueId,
}

pub struct TypeofVariable {
    symbol: SymbolId,
    assigned_operand: AssignedOperand?,
    is_operand_unchanged: bool,
}

pub union(enum) CreatedRequire {
    Variable: ExprId,
    Callee,
    Value: ValueId,
}

pub struct FunctionContext {
    builder: FunctionBuilder,
    function: FunctionId,
    key: FunctionKey,
    returned: DeclaredType,
    callees_read_on_answers: std.AutoHashMap(ValueId, ValueId),
    is_call_in_tail_position: bool,
    object_created_for_maker: ExprId?,
    names_that_maker_stores_under: std.array_list.Managed(Atom),
    only_argument_of_construction: ExprId?,
    statements_lowered_at_super_call: std.array_list.Managed(StmtId),
    counted_expression: u32?,
    does_file_name_library_modules: bool?,
    created_require_of_site: CreatedRequire?,
    destructured_position: u32?,
    step_before_test: ExprId?,
    typeof_variables: std.array_list.Managed(TypeofVariable),
    handler: Handler?,
    position: u32,
    nesting_depth: u32,
    has_reported_nesting: bool,

    static fn begin(allocator: std.mem.Allocator, file: auto, function: FunctionId): FunctionContext {
        return FunctionContext.begin_in_place(allocator, file, function);
    }

    static fn begin_in_place(allocator: std.mem.Allocator, file: auto, function: FunctionId): FunctionContext {
        const header = file.function_header(function);
        const key = file.function_key(function);
        const position = header.position;
        const returned = if (header.results.len > 0) header.results[0] else DeclaredType.untyped();
        const scratch = file.take_scratch();
        let builder = FunctionBuilder.new(header, scratch);
        builder.set_position(position);
        return FunctionContext{
            builder: move builder,
            function: function,
            key: key,
            returned: returned,
            callees_read_on_answers: std.AutoHashMap(ValueId, ValueId).init(allocator),
            is_call_in_tail_position: false,
            object_created_for_maker: null,
            names_that_maker_stores_under: std.array_list.Managed(Atom).init(allocator),
            only_argument_of_construction: null,
            statements_lowered_at_super_call: std.array_list.Managed(StmtId).init(allocator),
            counted_expression: null,
            does_file_name_library_modules: null,
            created_require_of_site: null,
            destructured_position: null,
            step_before_test: null,
            typeof_variables: std.array_list.Managed(TypeofVariable).init(allocator),
            handler: null,
            position: position,
            nesting_depth: 0,
            has_reported_nesting: false,
        };
    }

    fn finish(*_, file: auto) {
        _.finish_in_place(file);
    }

    fn finish_in_place(*_, file: auto) {
        std.debug.assert(_.handler == null);
        std.debug.assert(_.nesting_depth == 0);
        const finished = _.builder.finish_into_parts();
        file.put_scratch(finished.scratch);
        file.fragment.define_function(_.function, finished.body);
    }

    fn set_position(*_, file: auto, position: u32) {
        const written = file.hir.written_position(position);
        _.position = written;
        _.builder.set_position(written);
    }

    fn current_position(): u32 {
        return _.position;
    }

    fn mode(file: auto, innermost_scope: u32?): ECMAMode {
        const is_strict = if (scope := innermost_scope)
            file.bound.is_strict_scope(scope)
        else
            !_.builder.function().flags.is_sloppy();
        if (is_strict) return ECMAMode.Strict;
        return ECMAMode.Sloppy;
    }

    fn expect_builtin(*_, file: auto, value: ValueId, builtin: BuiltinId): ValueId {
        let expected_opt: Type? = null;
        if (builtin == BuiltinId.ModuleObjectExports) {
            if (layout := file.module_exports_layout(file.file)) {
                expected_opt = Type.layout(layout);
            } else {
                return value;
            }
        } else {
            expected_opt = Type.value_of_builtin(builtin);
            if (expected_opt == null) return value;
        }
        const expected = file.fragment.types.intern(expected_opt.?);
        return file.expect_type(*_, value, expected);
    }

    fn create_block(*_): BlockId {
        return _.create_block_under(_.handler);
    }

    fn create_block_under(*_, handler: Handler?): BlockId {
        return _.builder.create_block(handler);
    }

    fn create_unlikely_block(*_): BlockId {
        const block = _.create_block();
        _.builder.set_frequency(block, BlockFrequency.Unlikely);
        return block;
    }

    fn jump(*_, block: BlockId) {
        _.builder.jump_to(block);
    }

    fn jump_with(*_, block: BlockId, arguments: []const ValueId) {
        _.builder.jump_with_arguments(block, arguments);
    }

    fn continue_in(*_, block: BlockId) {
        _.builder.seal(block);
        _.builder.switch_to(block);
    }

    fn continue_in_new_block(*_) {
        const block = _.create_block();
        _.jump(block);
        _.continue_in(block);
    }

    fn begin_unreachable_block(*_) {
        std.debug.assert(!_.builder.is_open());
        const block = _.create_block();
        _.continue_in(block);
    }

    fn current_handler(): Handler? {
        return _.handler;
    }

    fn create_handler(*_, role: HandlerRole): Handler {
        return _.builder.create_handler(role, _.handler);
    }

    fn enter_handler(*_, handler: Handler): Handler? {
        const outer = _.handler;
        _.handler = handler;
        _.continue_in_new_block();
        return outer;
    }

    fn leave_handler(*_, outer: Handler?) {
        _.handler = outer;
        _.continue_in_new_block();
    }

    fn enter_nesting(*_, file: auto, position: u32): bool {
        if (!file.queries.is_stack_low() && file.is_safe_to_recurse()) {
            _.nesting_depth += 1;
            return true;
        }
        return _.refuse_nesting(file, position);
    }

    fn refuse_nesting(*_, file: auto, position: u32): bool {
        if (!_.has_reported_nesting) {
            _.has_reported_nesting = true;
            file.queries.answer_nothing_from_now_on();
            const span = file.span_at(position);
            let depth_buf: [16]u8 = undefined;
            const depth_str = std.fmt.bufPrint(depth_buf[0..], "{d}", .{_.nesting_depth}) catch "0";
            const args: [1][]const u8 = [depth_str];
            file.diagnostics.report_nested_too_deeply(span, args[0..1]);
        }
        return false;
    }

    fn leave_nesting(*_) {
        std.debug.assert(_.nesting_depth > 0);
        _.nesting_depth -= 1;
    }

    ~init() {
        _.callees_read_on_answers.deinit();
        _.names_that_maker_stores_under.deinit();
        _.statements_lowered_at_super_call.deinit();
        _.typeof_variables.deinit();
    }
}
