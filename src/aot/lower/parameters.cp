// Source: bun-v1.5.0 src/aot/lower/parameters.rs | Eco: decouple

pub import arguments from "./parameters/arguments.cp";
pub import binding from "./parameters/binding.cp";

pub const parameter_symbols = binding.parameter_symbols;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;

pub fn find_function_whose_arguments_are_counted(
    hir: auto, bound: auto, access: ExprId, known_length: Atom, fn_flags_mod: auto, hir_flags_mod: auto,
): FnId? {
    let obj: ExprId = 0;
    let name: Atom = 0;
    switch (hir.exprAt(access).kind) {
        .Dot dot => {
            if (dot.chain != .No) return null;
            obj = dot.obj;
            name = dot.name;
        }
        else => return null,
    }
    const object = hir.skip_type_assertions(obj);
    if (name != known_length) return null;
    switch (hir.exprAt(object).kind) {
        .Ident => {},
        else => return null,
    }
    let function: FnId = 0;
    switch (bound.binding(object)) {
        .Arguments unit => switch (unit) {
            .Function f => function = f,
            else => return null,
        },
        else => return null,
    }
    const other_ways = fn_flags_mod.HANDS_ARGUMENTS_ON | fn_flags_mod.HAS_DIRECT_EVAL | fn_flags_mod.HAS_ARGUMENTS_VARIABLE;
    const is_counted = !bound.function_flags(function).intersects(other_ways) &&
        !hir.fnAt(function).flags.intersects(hir_flags_mod.ASYNC | hir_flags_mod.GENERATOR) &&
        bound.dynamic_lookup_scope_expr(object) == null;
    return if (is_counted) function else null;
}

pub fn literal_argument_position(hir: auto, call: auto): u32? {
    let args = hir.ids(call.args);
    const first = args.next();
    if (first == null) return null;
    if (args.next() != null) return null;
    return literal_position(hir, first.?);
}

pub fn literal_position(hir: auto, expression: ExprId): u32? {
    switch (hir.exprAt(expression).kind) {
        .Number num_idx => {
            const value = hir.numbers[@as(usize, @intCast(num_idx))];
            if (value < 0.0 || value > 4294967295.0) return null;
            const position = @as(u32, @intFromFloat(value));
            if (@as(f64, @floatFromInt(position)) == value) return position;
            return null;
        }
        else => return null,
    }
}
