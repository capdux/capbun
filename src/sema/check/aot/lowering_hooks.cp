// Source: bun-v1.5.0 src/sema/check/aot/lowering_hooks.rs | Eco: standalone

pub type FileId = u32;
pub type ExprId = u32;
pub type TypeId = u32;
pub type TypeIdOpt = TypeId?;
pub type U32Opt = u32?;

pub type HandOn = *const fn (*!?) *!?;
pub type DropFn = *const fn (*!);

pub struct BoxedState {
    ptr: *!? = null,
    drop_fn: (DropFn)? = null,

    fn is_some(): bool { return _.ptr != null; }

    fn take(*_): BoxedState {
        const out = BoxedState{ ptr: _.ptr, drop_fn: _.drop_fn };
        _.ptr = null;
        _.drop_fn = null;
        return out;
    }

    fn reset(*_) {
        if (p := _.ptr) {
            if (d := _.drop_fn) d(p);
        }
        _.ptr = null;
        _.drop_fn = null;
    }

    ~init() {
        _.reset();
    }
}

pub struct KeptAnswers {
    of_lowering: BoxedState = BoxedState{},
    of_lowering_in_last_task: BoxedState = BoxedState{},
    hand_on_of_lowering: (HandOn)? = null,

    fn clear(*_) {
        if (hand_on := _.hand_on_of_lowering) {
            if (_.of_lowering.is_some()) {
                const prev = _.of_lowering.take();
                const handed = hand_on(prev.ptr);
                _.of_lowering_in_last_task.reset();
                _.of_lowering_in_last_task = BoxedState{ ptr: handed, drop_fn: prev.drop_fn };
                return;
            }
        }
        _.of_lowering.reset();
    }

    ~init() {
        _.of_lowering.reset();
        _.of_lowering_in_last_task.reset();
    }
}

pub struct LoweringCheckerHooks {
    aot_answers: KeptAnswers = KeptAnswers{},

    fn state_of_lowering(*_): *BoxedState! {
        return unsafe { &_.aot_answers.of_lowering };
    }

    fn hand_state_of_lowering_on_with(*_, hand_on: HandOn) {
        _.aot_answers.hand_on_of_lowering = hand_on;
    }

    fn state_of_lowering_in_last_task(*_): *BoxedState! {
        return unsafe { &_.aot_answers.of_lowering_in_last_task };
    }
}

pub struct LoweringQueries {
    ctx: *!? = null,
    file: FileId = 0,
    local_number: *const fn (TypeId) U32Opt,
    type_row: *const fn (*!?, TypeId) u32,
    cached_type_of_expr: *const fn (*!?, FileId, ExprId) TypeIdOpt,
    type_of_expr: *const fn (*!?, FileId, ExprId) TypeId,

    fn is_known_to_every_task(ty: TypeId): bool {
        return _.local_number(ty) == null;
    }

    fn row_of_type(*_, ty: TypeId): u32 {
        return _.type_row(_.ctx, ty);
    }

    fn type_left_by_check(*_, expression: ExprId): TypeId? {
        const left = _.cached_type_of_expr(_.ctx, _.file, expression);
        if (v := left) {
            const actual = _.type_of_expr(_.ctx, _.file, expression);
            std.debug.assert(v == actual);
        }
        return left;
    }
}
