// Source: bun-v1.5.0 src/aot/lower/types.rs | Eco: decouple

pub import contents from "./types/contents.cp";
pub import exploration from "./types/exploration.cp";
pub import mapping from "./types/mapping.cp";
pub import memo from "./types/memo.cp";
pub import shape_edges from "./types/shape_edges.cp";
pub import shape_table from "./types/shape_table.cp";

import ir_declared from "../ir/declared.cp";
import ir_ids from "../ir/ids.cp";
import ir_types from "../ir/types.cp";
import convert_mod from "./convert.cp";
import function_types_mod from "./function_types.cp";

pub const Mapped = ir_declared.Mapped;
pub const TypeId = ir_ids.TypeId;
pub const TypeTable = ir_types.TypeTable;
pub const CheckerTypeId = u32;
pub const ExprId = u32;

pub const find_contents_type = contents.find_contents_type;
pub const TypeMemo = memo.TypeMemo;

pub struct FactKey {
    ty: CheckerTypeId,
    fact: u8,
}

pub struct VariableElement {
    ty: CheckerTypeId,
    index: usize,
}

pub struct TypeState {
    conversions: convert_mod.ConversionState,
    function_types: function_types_mod.FunctionTypeState,
    exhausted: std.AutoHashMap(CheckerTypeId, void),
    facts: std.AutoHashMap(FactKey, bool),
    walk: exploration.Walk,
    first_variable_element: VariableElement?,

    static fn init(allocator: std.mem.Allocator): TypeState {
        return TypeState{
            conversions: convert_mod.ConversionState.init(allocator),
            function_types: function_types_mod.FunctionTypeState.init(allocator),
            exhausted: std.AutoHashMap(CheckerTypeId, void).init(allocator),
            facts: std.AutoHashMap(FactKey, bool).init(allocator),
            walk: exploration.Walk.init(allocator),
            first_variable_element: null,
        };
    }

    ~init() {
        _.conversions.~init();
        _.function_types.~init();
        _.exhausted.deinit();
        _.facts.deinit();
        _.walk.~init();
    }
}

pub struct MappedType {
    mapped: Mapped,
    weight: u32?,
}

pub enum EdgeKind: u8 {
    Transparent,
    Contents,
}

pub struct TypeEdge {
    kind: EdgeKind,
    target: CheckerTypeId,
}

pub const TypeEdges = std.array_list.Managed(TypeEdge);

pub struct ExploredType {
    ty: CheckerTypeId,
    edges: TypeEdges,

    ~init() {
        _.edges.deinit();
    }
}

fn find_known_fact(file: auto, ty: CheckerTypeId, fact: u8): bool? {
    if (kept := file.queries.find_kept_fact(ty, fact)) {
        return kept;
    }
    return file.types.facts.get(FactKey{ ty: ty, fact: fact });
}

fn keep_fact(file: auto, ty: CheckerTypeId, fact: u8, holds: bool, unstable_answers: u64)! {
    if (!file.queries.keep_fact(ty, fact, holds, unstable_answers)) {
        file.types.facts.put(FactKey{ ty: ty, fact: fact }, holds)?;
    }
}

pub fn find_fact(
    file: auto,
    ty: CheckerTypeId,
    fact: u8,
    compute_fn: auto,
): bool! {
    if (known := find_known_fact(file, ty, fact)) {
        return known;
    }
    const unstable_answers = file.queries.count_unstable_answers();
    const holds = compute_fn(file, ty);
    keep_fact(file, ty, fact, holds, unstable_answers)?;
    return holds;
}

fn find_tuple_contents(file: auto, container: CheckerTypeId): TypeId? {
    const clean = file.queries.without_nullish(container) catch return null;
    const shape = file.queries.type_shape(clean) catch return null;
    switch (shape.kind) {
        .Tuple tup => {
            let result = TypeTable.NEVER;
            for (element of tup.elements) {
                switch (element.kind) {
                    .Required, .Optional, .Rest => {
                        const held = file.map_type_at(element.ty).ty;
                        result = file.fragment.types.unionTypes(result, held);
                    }
                    .Variadic => return null,
                }
            }
            if (result != TypeTable.NEVER) return result;
            return null;
        }
        .Int32 i32_shape => return find_tuple_contents(file, i32_shape.base),
        else => return null,
    }
}

fn inferred_literal_contents(file: auto, literal: ExprId): TypeId {
    if (!file.is_checked()) return TypeTable.ANYTHING;
    const list = file.queries.expression_type(literal) catch return TypeTable.ANYTHING;
    const element = file.find_array_element_type(list);
    if (element == null) return TypeTable.ANYTHING;
    const shape = file.queries.type_shape(element.?) catch return TypeTable.ANYTHING;
    return switch (shape.kind) {
        .Number => TypeTable.NUMBER,
        else => TypeTable.ANYTHING,
    };
}

pub fn literal_holds_inferred_numbers(file: auto, literal: ExprId): bool {
    switch (file.hir.exprAt(literal).kind) {
        .Array => return inferred_literal_contents(file, literal) == TypeTable.NUMBER,
        else => return false,
    }
}

pub fn array_literal_contents(file: auto, literal: ExprId): TypeId {
    const ctx_opt = file.queries.contextual_type(literal) catch return inferred_literal_contents(file, literal);
    if (ctx_opt == null) return inferred_literal_contents(file, literal);
    const container = ctx_opt.?;
    if (element := file.find_array_element_type(container)) {
        return file.map_type_at(element).ty;
    }
    if (tup_contents := find_tuple_contents(file, container)) {
        return tup_contents;
    }
    return TypeTable.ANYTHING;
}

pub fn lists_int32(file: auto, ty: CheckerTypeId, fact_lists_int32: u8): bool! {
    return find_fact(file, ty, fact_lists_int32, shape_table.lists_int32);
}
