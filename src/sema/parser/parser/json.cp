// Source: bun-v1.5.0 src/sema/parser/parser/json.rs | Eco: standalone
//! Parses a JSON file as a source file (`parseJSONText`), returning a synthetic `export =` stmt.

pub const ExprId = u32;
pub const StmtId = u32;

pub enum JsonToken: u8 { Eof, OpenBracket, True, False, Null, Minus, Number, String, Colon, Other }
pub struct JsonSpan { start: u32 = 0, len: u32 = 0 }
pub struct JsonUnary { operand: ExprId }
pub union(enum) JsonExprKind { Unary: JsonUnary, Object: JsonSpan, Array: JsonSpan }
pub struct JsonStmt { value: ExprId, start: u32 = 0, loc_start: u32 = 0, loc_end: u32 = 0 }

/// Callback interface matching `Parser<'_, GENERAL>` operations used by `json_text`.
pub struct JsonParserHooks {
    ctx: *!,
    pos_fn: *const fn (*!) u32,
    token_fn: *const fn (*!) JsonToken,
    next_fn: *const fn (*!) void,
    save_fn: *const fn (*!) usize,
    restore_fn: *const fn (*!, usize) void,
    has_failed_fn: *const fn (*!) bool,
    lhs_expr_fn: *const fn (*!) ExprId,
    primary_expr_fn: *const fn (*!) ExprId,
    object_lit_fn: *const fn (*!) ExprId,
    finish_expr_fn: *const fn (*!, JsonExprKind, u32) ExprId,
    add_expr_fn: *const fn (*!, JsonExprKind, u32, u32) ExprId,
    error_at_token_fn: *const fn (*!, u32) void,
    ids_len_fn: *const fn (*!) usize,
    ids_get_fn: *const fn (*!, usize) ExprId?,
    ids_push_fn: *const fn (*!, ExprId) void,
    ids_truncate_fn: *const fn (*!, usize) void,
    take_ids_fn: *const fn (*!, usize) JsonSpan,
    push_stmt_fn: *const fn (*!, JsonStmt) StmtId,
    set_lists_fn: *const fn (*!, u32) void,

    fn is_not_property_name(*_): bool {
        _.next_fn(_.ctx);
        return _.token_fn(_.ctx) != .Colon;
    }

    fn look_ahead_not_prop(*_): bool {
        const snap = _.save_fn(_.ctx);
        const ok = _.is_not_property_name();
        _.restore_fn(_.ctx, snap);
        return ok;
    }

    fn look_ahead_neg_num(*_): bool {
        const snap = _.save_fn(_.ctx);
        _.next_fn(_.ctx);
        const ok = _.token_fn(_.ctx) == .Number && _.is_not_property_name();
        _.restore_fn(_.ctx, snap);
        return ok;
    }

    /// `parseJSONText`: parses JSON top-level value(s) into a synthetic `export =` statement.
    fn json_text(*_): StmtId {
        const start = _.pos_fn(_.ctx);
        const base = _.ids_len_fn(_.ctx);
        _.set_lists_fn(_.ctx, 0);
        while (_.token_fn(_.ctx) != .Eof) {
            const tok = _.token_fn(_.ctx);
            const is_value = switch (tok) {
                .OpenBracket, .True, .False, .Null => true,
                .Minus => _.look_ahead_neg_num(),
                .Number, .String => _.look_ahead_not_prop(),
                else => false,
            };
            const expr = if (tok == .Minus && is_value) blk: {
                const minus = _.pos_fn(_.ctx);
                _.next_fn(_.ctx);
                const operand = _.lhs_expr_fn(_.ctx);
                break :blk _.finish_expr_fn(_.ctx, JsonExprKind{ Unary: JsonUnary{ operand: operand } }, minus);
            } else if (is_value) _.primary_expr_fn(_.ctx) else _.object_lit_fn(_.ctx);
            if (_.has_failed_fn(_.ctx)) break;
            _.ids_push_fn(_.ctx, expr);
            if (_.ids_len_fn(_.ctx) == base + 1 && _.token_fn(_.ctx) != .Eof) _.error_at_token_fn(_.ctx, 1012);
        }
        const count = _.ids_len_fn(_.ctx) - base;
        let value: ExprId = 0;
        if (count == 1) {
            if (only := _.ids_get_fn(_.ctx, base)) {
                _.ids_truncate_fn(_.ctx, base);
                value = only;
            }
        } else if (count == 0) {
            value = _.add_expr_fn(_.ctx, JsonExprKind{ Object: JsonSpan{} }, start, start);
        } else {
            value = _.finish_expr_fn(_.ctx, JsonExprKind{ Array: _.take_ids_fn(_.ctx, base) }, start);
        }
        return _.push_stmt_fn(_.ctx, JsonStmt{ value: value });
    }
}
