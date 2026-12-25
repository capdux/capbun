// Source: bun-v1.5.0 src/sema/check/order.rs | Eco: standalone
//! The order in which queries are made: resolves enclosing calls outermost-first for top-level queries.

pub const FileId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;

pub union(enum) PatParent { Param: u32, Var: u32, Other }
pub union(enum) Parent { Stmt: StmtId, Other }
pub struct BoundIndex { param_fn: []const FnId, var_stmt: []const StmtId }

pub struct OrderState {
    stack_len: usize = 0,
    contextual_len: usize = 0,
    questions_in_progress: bool = false,
    work: u64 = 0,
    last_prepared_file: FileId = NONE_ID,
    last_prepared_fn: FnId = NONE_ID,
    ctx: *!,
    ask_fn: (*const fn (*!) void)? = null,
    is_rejected_expr_fn: *const fn (*!, FileId, ExprId) bool,
    prepare_enclosing_fn: *const fn (*!, FileId, ExprId) void,
    prepare_fn_cb: *const fn (*!, FileId, FnId) void,
    prepare_parent_fn: *const fn (*!, FileId, Parent) void,
    bound_fn: *const fn (*!, FileId) BoundIndex,
    root_decl_fn: *const fn (BoundIndex, PatId) PatParent,

    /// True if no query is in progress, so the current query is a top-level query.
    fn is_top_level_query(): bool {
        return _.stack_len == 0 && _.contextual_len == 0 && !_.is_asked_before_check();
    }

    /// See `Visits::AfterQuestions`. Asked in the visit of the first file.
    fn ask_before_check(*_) {
        if (cb := _.ask_fn) cb(_.ctx);
    }

    /// True while TypeScript's test harness asks about a program that isn't checked yet.
    fn is_asked_before_check(): bool {
        return _.questions_in_progress;
    }

    /// Returns true if anything may have been computed.
    fn prepare_query_for_expr(*_, file: FileId, expr: ExprId): bool {
        if (!_.is_top_level_query() || expr == NONE_ID || _.is_rejected_expr_fn(_.ctx, file, expr)) return false;
        const requested = _.work;
        _.prepare_enclosing_fn(_.ctx, file, expr);
        return _.work != requested;
    }

    fn prepare_query_for_fn(*_, file: FileId, func: FnId): bool {
        const is_from_outside = _.is_top_level_query();
        if (is_from_outside) _.prepare_fn_unless_prepared_last(file, func);
        return is_from_outside;
    }

    fn prepare_fn_unless_prepared_last(*_, file: FileId, func: FnId) {
        if (_.last_prepared_file != file || _.last_prepared_fn != func) {
            _.last_prepared_file = file;
            _.last_prepared_fn = func;
            _.prepare_fn_cb(_.ctx, file, func);
        }
    }

    fn prepare_query_for_pat(*_, file: FileId, pat: PatId): bool {
        if (!_.is_top_level_query()) return false;
        const bound = _.bound_fn(_.ctx, file);
        switch (_.root_decl_fn(bound, pat)) {
            .Param p => {
                const idx: usize = @intCast(p);
                if (idx < bound.param_fn.len) _.prepare_fn_unless_prepared_last(file, bound.param_fn[idx]);
            },
            .Var d => {
                const idx: usize = @intCast(d);
                if (idx < bound.var_stmt.len && bound.var_stmt[idx] != NONE_ID) {
                    _.prepare_parent_fn(_.ctx, file, Parent{ Stmt: bound.var_stmt[idx] });
                }
            },
            .Other => {},
        }
        return true;
    }
}
