// Source: bun-v1.5.0 src/aot/lower/exception.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";

pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const StmtId = u32;
pub const VarDeclId = u32;

pub fn emit_throw(lowering: auto, value: ValueId) {
    lowering.builder.throw(value);
    lowering.begin_unreachable_block();
}

pub fn emit_throw_runtime_error(
    lowering: auto,
    error_kind: RuntimeErrorKind,
    name: StringId?,
) {
    const value = lowering.builder.new_runtime_error(error_kind, name);
    emit_throw(lowering, value);
}

pub fn lower_try(
    lowering: auto,
    statement: StmtId,
    block: StmtId,
    param: VarDeclId,
    catch_body: StmtId,
    finalizer: StmtId,
) {
    if (lowering.is_stmt_some(finalizer)) {
        lowering.begin_cleanup_that_reads_fields();
    }
    if (lowering.is_stmt_some(catch_body)) {
        const hir = lowering.file.hir;
        const after = lowering.create_block();
        const handler = lowering.begin_handler_that_reads_fields();
        lowering.lower_statement(block);
        lowering.end_handler(handler);
        lowering.jump(after);

        lowering.continue_in(handler.block());
        lowering.set_position(hir.stmtAt(catch_body).start);
        const caught = lowering.builder.catch_value();
        lowering.read_what_was_stored_under_handlers(statement);
        const scope = lowering.enter_own_scope(statement);
        if (lowering.is_var_decl_some(param)) {
            lowering.bind_pattern(hir.varDeclAt(param).pat, caught, null);
        }
        lowering.lower_statement(catch_body);
        lowering.leave_own_scope(scope);
        lowering.jump(after);
        lowering.continue_in(after);
    } else {
        lowering.lower_statement(block);
    }
    if (lowering.is_stmt_some(finalizer)) {
        lowering.end_cleanup_shared_finalizer(statement, finalizer);
    }
}
