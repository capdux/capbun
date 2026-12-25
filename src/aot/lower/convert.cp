// Source: bun-v1.5.0 src/aot/lower/convert.rs | Eco: decouple

pub import calls from "./convert/calls.cp";
pub import edges from "./convert/edges.cp";
pub import family_facts from "./convert/family_facts.cp";
pub import flows from "./convert/flows.cp";
pub import int32_flows from "./convert/int32_flows.cp";
pub import members from "./convert/members.cp";
pub import patterns from "./convert/patterns.cp";

import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_types from "../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const Mapped = ir_declared.Mapped;
pub const PositionFlags = ir_declared.PositionFlags;
pub const IllTypedCause = ir_gen.IllTypedCause;
pub const FunctionId = ir_ids.FunctionId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const TypeTable = ir_types.TypeTable;
pub const Construct = edges.Construct;
pub const FamilyFacts = family_facts.FamilyFacts;

pub const CheckerTypeId = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const TypeNodeId = u32;

pub struct ConvertedValue {
    ty: TypeId,
    is_checked: bool,
}

pub struct ConvertedValues {
    function: FunctionId?,
    values: std.array_list.Managed(ConvertedValue?),

    static fn init(allocator: std.mem.Allocator): ConvertedValues {
        return ConvertedValues{
            function: null,
            values: std.array_list.Managed(ConvertedValue?).init(allocator),
        };
    }

    ~init() {
        _.values.deinit();
    }

    fn enter(*_, function: FunctionId) {
        if (_.function == null || _.function.? != function) {
            _.function = function;
            _.values.clearRetainingCapacity();
        }
    }

    fn get(*_, function: FunctionId, value: ValueId): ConvertedValue? {
        _.enter(function);
        const idx = @as(usize, @intCast(value));
        if (idx >= _.values.items.len) return null;
        return _.values.items[idx];
    }

    fn record(*_, function: FunctionId, value: ValueId, position: DeclaredType)! {
        _.enter(function);
        const idx = @as(usize, @intCast(value));
        while (_.values.items.len <= idx) {
            _.values.append(null)?;
        }
        _.values.items[idx] = ConvertedValue{
            ty: position.ty,
            is_checked: !ir_declared.declaredTypeIsExpected(position),
        };
    }
}

pub struct TypePairKey {
    left: CheckerTypeId,
    right: CheckerTypeId,
}

pub struct ConversionState {
    written_expressions: std.AutoHashMap(ExprId, CheckerTypeId?),
    converted_values: ConvertedValues,
    followed_parts: std.AutoHashMap(TypePairKey, u8),
    recorded_flows: flows.RecordedFlows,

    static fn init(allocator: std.mem.Allocator): ConversionState {
        return ConversionState{
            written_expressions: std.AutoHashMap(ExprId, CheckerTypeId?).init(allocator),
            converted_values: ConvertedValues.init(allocator),
            followed_parts: std.AutoHashMap(TypePairKey, u8).init(allocator),
            recorded_flows: flows.RecordedFlows.init(allocator),
        };
    }

    ~init() {
        _.written_expressions.deinit();
        _.converted_values.~init();
        _.followed_parts.deinit();
        _.recorded_flows.~init();
    }
}

pub fn establishes_type(position: DeclaredType): bool {
    return !ir_declared.declaredTypeIsExpected(position);
}

fn emit_convert(
    lowering: auto,
    value: ValueId,
    position: DeclaredType,
    cause: IllTypedCause,
): ValueId! {
    const converted = lowering.builder.convert(value, position, cause);
    lowering.file.types.conversions.converted_values.record(
        lowering.function,
        converted,
        position,
    )?;
    return converted;
}

fn is_converted(lowering: auto, value: ValueId, position: DeclaredType): bool {
    if (position.flags.contains(PositionFlags.IS_INT32_PROMISE)) {
        return false;
    }
    const existing = lowering.file.types.conversions.converted_values.get(
        lowering.function,
        value,
    );
    if (conv := existing) {
        return conv.ty == position.ty &&
            (conv.is_checked || ir_declared.declaredTypeIsExpected(position));
    }
    return false;
}

pub fn is_converted_within(lowering: auto, value: ValueId, position: DeclaredType): bool {
    if (ir_declared.declaredTypeIsExpected(position) || position.ty == TypeTable.ANYTHING) {
        return true;
    }
    const existing = lowering.file.types.conversions.converted_values.get(
        lowering.function,
        value,
    );
    if (conv := existing) {
        return lowering.file.fragment.types.unionTypes(position.ty, conv.ty) == position.ty;
    }
    return false;
}

pub fn convert_as(
    lowering: auto,
    value: ValueId,
    initial_position: DeclaredType,
    source: ExprId?,
    construct: Construct,
): ValueId! {
    const flags = initial_position.flags;
    const is_promise = flags.contains(PositionFlags.IS_INT32_PROMISE);
    const owes_proof = switch (construct) {
        .Flow => true,
        .Assertion => !flags.contains(PositionFlags.IS_DECLARED_BY_DEPENDENCY),
        else => false,
    };
    const source_safe = if (src := source) lowering.file.breaks_no_int32_promise(src) else false;
    const breaks_no_promise = is_promise && (!owes_proof || source_safe);
    let position = initial_position;
    if (breaks_no_promise) {
        position.flags = flags.without(PositionFlags.IS_INT32_PROMISE);
    }
    if (position.ty == TypeTable.ANYTHING) return value;
    if (is_converted(lowering, value, position)) return value;
    const cause = edges.find_cause(lowering.file, position, source, construct);
    lowering.describe_int32_flow(position, source, construct);
    return emit_convert(lowering, value, position, cause);
}

pub fn convert_initializer(
    lowering: auto,
    value: ValueId,
    position: DeclaredType,
    initializer: ExprId?,
): ValueId! {
    const target_position = lowering.position();
    if (init_expr := initializer) {
        lowering.set_position(lowering.file.hir.exprAt(init_expr).pos);
    }
    const converted = convert(lowering, value, position, initializer)?;
    lowering.set_position(target_position);
    return converted;
}

pub fn convert_assertion(lowering: auto, assertion: ExprId, value: ValueId): ValueId! {
    let expr: ExprId = 0;
    let ty: TypeNodeId = 0;
    switch (lowering.file.hir.exprAt(assertion).kind) {
        .As as_node => {
            expr = as_node.expr;
            ty = as_node.ty;
        }
        else => {
            std.debug.assert(false);
            return value;
        }
    }
    const position = assertion_position(lowering.file, ty);
    if (written := lowering.file.queries.written_type(ty).written()) {
        lowering.file.record_flow_into_written_type(expr, written);
    }
    const at = lowering.position();
    if (position.flags.contains(PositionFlags.IS_INT32_PROMISE)) {
        lowering.set_position(lowering.file.hir.typeAt(ty).pos);
    }
    const converted = convert_as(lowering, value, position, expr, Construct.Assertion)?;
    lowering.set_position(at);
    return converted;
}

pub fn state_int32_of_read(lowering: auto, read: ExprId, value: ValueId): ValueId! {
    if (position := edges.position_of_int32_read(lowering.file, read)) {
        return convert_read(lowering, value, position, Construct.Flow);
    }
    return value;
}

pub fn state_int32_of_binding(
    lowering: auto,
    pattern: PatId,
    value: ValueId,
    positions_mod: auto,
): ValueId! {
    if (!positions_mod.has_int32_promise(lowering.file)) return value;
    if (position := lowering.file.position_of_int32_binding(pattern)) {
        return convert_read(lowering, value, position, Construct.Flow);
    }
    return value;
}

fn convert_read(
    lowering: auto,
    value: ValueId,
    position: DeclaredType,
    construct: Construct,
): ValueId! {
    if (position.ty == TypeTable.NEVER) return value;
    return convert_as(lowering, value, position, null, construct);
}

pub fn expect_type(lowering: auto, value: ValueId, expected: TypeId): ValueId! {
    if (expected == TypeTable.ANYTHING || expected == TypeTable.NEVER) {
        return value;
    }
    const position = ir_declared.declaredTypeNew(
        Mapped.expected(expected),
        null,
        PositionFlags{},
    );
    if (is_converted(lowering, value, position)) return value;
    return emit_convert(lowering, value, position, IllTypedCause.None);
}

pub fn assertion_position(file: auto, ty: TypeNodeId): DeclaredType {
    return file.annotation_position(ty);
}

pub fn convert(
    lowering: auto,
    value: ValueId,
    position: DeclaredType,
    source: ExprId?,
): ValueId! {
    return convert_as(lowering, value, position, source, Construct.Flow);
}
