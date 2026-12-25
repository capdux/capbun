// Source: bun-v1.5.0 src/aot/lower/expected_result.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";
import ir_types from "../ir/types.cp";

pub const BuiltinClass = builtins_id.BuiltinClass;
pub const BuiltinId = builtins_id.BuiltinId;
pub const BuiltinName = builtins_id.BuiltinName;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const ExpectedResult = ir_gen.ExpectedResult;
pub const ExpectedResultFlags = ir_gen.ExpectedResultFlags;
pub const LimitId = ir_gen.LimitId;
pub const Primitives = ir_types.Primitives;
pub const TypeTable = ir_types.TypeTable;

pub const CheckerTypeId = u32;
pub const ExprId = u32;

pub fn find_expected_result(file: auto, call: ExprId, builtins_mod: auto): ExpectedResultId? {
    const hir = file.hir;
    let id: u32 = 0;
    let is_tagged = false;
    switch (hir.exprAt(call).kind) {
        .Call call_id => id = call_id,
        .TaggedTemplate call_id => {
            id = call_id;
            is_tagged = true;
        }
        else => return null,
    }
    const has_type_arguments = !hir.list_at(hir.callAt(id).type_args).is_empty();
    const may_be_query = is_tagged && file.is_checked();
    if (!has_type_arguments && !may_be_query) {
        return find_result_written_over_parse(file, call, builtins_mod);
    }
    const target_opt = file.queries.resolved_call(call) catch return null;
    if (target_opt == null) return null;
    const target = target_opt.?;
    if (!has_type_arguments && !answers_query(file, target, builtins_mod)) {
        return null;
    }
    return find_written_result(file, call, target, builtins_mod);
}

fn find_result_written_over_parse(file: auto, call: ExprId, builtins_mod: auto): ExpectedResultId? {
    const hir = file.hir;
    let id: u32 = 0;
    switch (hir.exprAt(call).kind) {
        .Call call_id => id = call_id,
        else => return null,
    }
    const callee = file.skip_type_syntax(hir.callAt(id).callee);
    const callee_builtin = file.builtins.builtin_of_expression(callee);
    if (callee_builtin == null || callee_builtin.? != BuiltinId.JSONParse) {
        const flags = ExpectedResultFlags.IS_MADE_BY_PARSER.with(ExpectedResultFlags.IS_ROWS_OF_QUERY);
        if (parses_body(file, callee, builtins_mod)) {
            return add_result_written_over_parse(file, call, flags);
        }
        return null;
    }
    let arguments = hir.ids(hir.callAt(id).args);
    const text = arguments.next();
    if (text == null || arguments.next() != null) return null;
    switch (hir.exprAt(text.?).kind) {
        .Spread => return null,
        else => {}
    }
    return add_result_written_over_parse(file, call, ExpectedResultFlags.IS_MADE_BY_PARSER);
}

fn parses_body(file: auto, callee: ExprId, builtins_mod: auto): bool {
    let holder_expr: ExprId = 0;
    let name_atom: u32 = 0;
    switch (file.hir.exprAt(callee).kind) {
        .Dot dot => {
            holder_expr = dot.obj;
            name_atom = dot.name;
        }
        else => return false,
    }
    const name_opt = file.inputs.builtin_names.get(name_atom);
    if (name_opt == null) return false;
    const name = name_opt.?;
    if (!builtins_mod.is_name_of_parser(name)) return false;
    const holder_ty = file.queries.expression_type(holder_expr) catch return false;
    const mapped = file.map_type_at(holder_ty).ty;
    const classes = file.fragment.types.get(mapped).classes;
    if (classes.len == 0) return false;
    for (part of classes) {
        if (!is_body_parser(part.builtin_class, name, builtins_mod)) return false;
    }
    return true;
}

fn add_result_written_over_parse(
    file: auto,
    call: ExprId,
    flags: ExpectedResultFlags,
): ExpectedResultId? {
    const ty = find_type_written_over(file, call);
    if (ty == null) return null;
    const limit = LimitId.MaxExpectedResultLayouts;
    const layouts = file.collect_reached_layouts(ty.?, limit, true);
    if (layouts == null) return null;
    if (!holds_all_layouts_of(file, ty.?, layouts.?)) return null;
    file.note_what_is_built(ty.?, limit);
    const expected = ExpectedResult{ ty: ty.?, layouts: layouts.?, flags: flags };
    return file.fragment.add_expected_result(expected);
}

fn holds_all_layouts_of(file: auto, ty: TypeId, layouts: []const LayoutId): bool {
    const named = file.fragment.types.get(ty).layouts;
    for (layout of named) {
        let lo: usize = 0;
        let hi: usize = layouts.len;
        let found = false;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (layouts[mid] == layout) {
                found = true;
                break;
            }
            if (layouts[mid] < layout) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (!found) return false;
    }
    return true;
}

fn find_type_written_over(file: auto, initial_value: ExprId): TypeId? {
    let value = initial_value;
    while (true) {
        const written = file.queries.contextual_type_of_settled_value(value) catch return null;
        const ty = if (w := written) result_type(file, w) else TypeTable.ANYTHING;
        if (ty != TypeTable.ANYTHING) return ty;
        let around: ExprId = 0;
        switch (file.bound.parent_of_expr(value)) {
            .Expr e => around = e,
            else => return null,
        }
        switch (file.hir.exprAt(around).kind) {
            .As as_node => {
                if (as_node.expr != value) return null;
            }
            else => return null,
        }
        value = around;
    }
}

fn find_builtin_of_signature(file: auto, target: auto, builtins_mod: auto): BuiltinId? {
    const decl = target.declaration;
    if (decl == null) return null;
    const types = file.inputs.builtin_types;
    const index = types.value_of_call_signature(file.queries.files(), decl.?);
    if (index == null) return null;
    if (val := builtins_mod.builtin_value_of(index.?)) {
        return builtins_mod.canonical_id(val);
    }
    return null;
}

fn answers_query(file: auto, target: auto, builtins_mod: auto): bool {
    if (b := find_builtin_of_signature(file, target, builtins_mod)) {
        return builtins_mod.answers_query(b);
    }
    return false;
}

fn type_of_rows(file: auto, call: ExprId, query: CheckerTypeId): TypeId {
    const awaited = file.queries.awaited_type(query) catch null;
    const settled = if (a := awaited) result_type(file, a) else TypeTable.ANYTHING;
    if (settled != TypeTable.ANYTHING) return settled;
    const ctx = file.queries.contextual_type_of_settled_value(call) catch return TypeTable.ANYTHING;
    if (written := ctx) return result_type(file, written);
    return TypeTable.ANYTHING;
}

fn result_type(file: auto, ty: CheckerTypeId): TypeId {
    const mapped = file.map_type_at(ty);
    if (!mapped.is_checked || mapped.ty == TypeTable.ANYTHING) {
        return TypeTable.ANYTHING;
    }
    const listed = file.queries.without_nullish(ty) catch return mapped.ty;
    if (listed == ty) {
        return file.fragment.types.without_primitives(mapped.ty, Primitives.NULLISH);
    }
    return mapped.ty;
}

fn find_written_result(
    file: auto,
    call: ExprId,
    target: auto,
    builtins_mod: auto,
): ExpectedResultId? {
    if (decl := target.declaration) {
        if (has_body(file, decl)) return null;
    }
    const builtin = find_builtin_of_signature(file, target, builtins_mod);
    const is_query = if (b := builtin) builtins_mod.answers_query(b) else false;
    let ty: TypeId = TypeTable.ANYTHING;
    if (is_query) {
        const checked = target.result.checked catch return null;
        ty = type_of_rows(file, call, checked);
    } else {
        switch (target.result.written) {
            .Written w => ty = result_type(file, w),
            else => return null,
        }
    }
    if (ty == TypeTable.ANYTHING) return null;
    const limit = LimitId.MaxExpectedResultLayouts;
    const is_parser = if (b := builtin) builtins_mod.is_parser(b) else false;
    const layouts = file.collect_reached_layouts(ty, limit, is_parser);
    if (layouts == null) return null;
    if (!holds_all_layouts_of(file, ty, layouts.?)) return null;
    let flags = ExpectedResultFlags{};
    if (is_query) {
        flags = ExpectedResultFlags.IS_ROWS_OF_QUERY;
    } else if (is_parser) {
        flags = ExpectedResultFlags.IS_MADE_BY_PARSER;
    }
    const expected = ExpectedResult{ ty: ty, layouts: layouts.?, flags: flags };
    if (builtin == null) {
        return file.fragment.add_described_result(expected);
    }
    if (is_parser) {
        file.note_what_is_built(ty, limit);
    }
    return file.fragment.add_expected_result(expected);
}

pub fn lowering_find_expected_result(lowering: auto, call: ExprId, builtins_mod: auto): ExpectedResultId? {
    return find_expected_result(lowering.file, call, builtins_mod);
}

fn is_body_parser(cls: BuiltinClass, name: BuiltinName, builtins_mod: auto): bool {
    const prototype = builtins_mod.class_data(cls).prototype;
    if (prototype == null) return false;
    switch (builtins_mod.member(prototype.?, name)) {
        .Found method => {
            const canonical = builtins_mod.canonical_id(method);
            return builtins_mod.is_parser(canonical) && !builtins_mod.answers_query(canonical);
        }
        else => return false,
    }
}

fn has_body(file: auto, declaration: auto): bool {
    const fn_node = file.queries.files().hir(declaration.file).fnAt(declaration.function);
    return switch (fn_node.body) {
        .None => false,
        else => true,
    };
}
