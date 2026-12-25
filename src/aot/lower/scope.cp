// Source: bun-v1.5.0 src/aot/lower/scope.rs | Eco: decouple

pub import analysis from "./scope/analysis.cp";
pub import bindings from "./scope/bindings.cp";
pub import called_declarations from "./scope/called_declarations.cp";
pub import called_initializers from "./scope/called_initializers.cp";
pub import dead_zone from "./scope/dead_zone.cp";
pub import dynamic from "./scope/dynamic.cp";
pub import enter from "./scope/enter.cp";
pub import environments from "./scope/environments.cp";
pub import eval from "./scope/eval.cp";
pub import identifiers from "./scope/identifiers.cp";
pub import lexical_owners from "./scope/lexical_owners.cp";
pub import plan from "./scope/plan.cp";
pub import registries from "./scope/registries.cp";
pub import state from "./scope/state.cp";
pub import variables from "./scope/variables.cp";
pub import walk from "./scope/walk.cp";

import ir_declared from "../ir/declared.cp";
import ir_ids from "../ir/ids.cp";
import ir_gen from "../ir/generated.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const ValueId = ir_ids.ValueId;
pub const ClassSlot = ir_gen.ClassSlot;

pub const Atom = u32;
pub const Binding = u64;
pub const CommonJsVariable = u8;
pub const ExprId = u32;
pub const FileId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

pub const ScopeAnalysis = analysis.ScopeAnalysis;
pub const ArgumentsObject = analysis.ArgumentsObject;
pub const BindingForm = analysis.BindingForm;
pub const BindingRef = analysis.BindingRef;
pub const Placement = analysis.Placement;
pub const Storage = analysis.Storage;
pub const CalledByName = called_declarations.CalledByName;
pub const find_declaration_called_by_name = called_declarations.find_declaration_called_by_name;
pub const find_declaration_made_at_first_read = called_declarations.find_declaration_made_at_first_read;
pub const find_function_that_initializes = called_initializers.find_function_that_initializes;
pub const MakerOfScope = enter.MakerOfScope;
pub const ResolvedFields = environments.ResolvedFields;
pub const environment_layout = environments.environment_layout;
pub const instance_layout = environments.instance_layout;
pub const NamesOfFileForEvals = eval.NamesOfFileForEvals;
pub const lower_direct_eval = eval.lower_direct_eval;
pub const find_tested_local = identifiers.find_tested_local;
pub const is_let_declaration = plan.is_let_declaration;
pub const holds_registry = registries.holds_registry;
pub const ScopeState = state.ScopeState;
pub const DeadZone = state.DeadZone;
pub const LocalBinding = state.LocalBinding;
pub const Initialization = walk.Initialization;
pub const Made = walk.Made;
pub const WalkedFunction = walk.WalkedFunction;
pub const WalkedFunctionId = walk.WalkedFunctionId;

pub struct SlotOrder {
    kind: u8,
    extra: u32,
}

pub union(enum) ScopeSlot {
    This,
    NewTarget,
    Callee,
    HomeObject,
    Arguments,
    ArgumentsBinding,
    CommonJs: CommonJsVariable,
    WithObject,
    EvalVariables,
    ParameterEvalVariables,
    ModuleInstance,
    Class: ClassSlot,
    TemplateObject: ExprId,

    fn order(): SlotOrder {
        return switch (_) {
            .This => SlotOrder{ kind: 0, extra: 0 },
            .NewTarget => SlotOrder{ kind: 1, extra: 0 },
            .Callee => SlotOrder{ kind: 2, extra: 0 },
            .HomeObject => SlotOrder{ kind: 3, extra: 0 },
            .Arguments => SlotOrder{ kind: 4, extra: 0 },
            .ArgumentsBinding => SlotOrder{ kind: 5, extra: 0 },
            .CommonJs v => SlotOrder{ kind: 6, extra: @as(u32, @intCast(v)) },
            .WithObject => SlotOrder{ kind: 7, extra: 0 },
            .EvalVariables => SlotOrder{ kind: 8, extra: 0 },
            .ParameterEvalVariables => SlotOrder{ kind: 9, extra: 0 },
            .ModuleInstance => SlotOrder{ kind: 10, extra: 0 },
            .Class cs => switch (cs) {
                .ClassObject => SlotOrder{ kind: 11, extra: 0 },
                .ClassToken => SlotOrder{ kind: 12, extra: 0 },
                .ComputedKey m => SlotOrder{ kind: 13, extra: m },
                .StaticField m => SlotOrder{ kind: 14, extra: m },
                .PrivateMethod m => SlotOrder{ kind: 15, extra: m },
                .DecoratorState => SlotOrder{ kind: 16, extra: 0 },
                .TokenOfMorePrivateNames first => SlotOrder{ kind: 17, extra: first },
            },
            .TemplateObject expr => SlotOrder{ kind: 18, extra: expr },
        };
    }
}

pub struct BindingTargetInfo {
    binding: Binding,
    name: Atom,
    is_dead_zone_tested: bool,
}

pub struct DynamicTargetInfo {
    binding: Binding,
    name: Atom,
    holder: ValueId,
}

pub struct MemberOfTargetInfo {
    binding: Binding,
    name: Atom,
    container: ValueId,
}

pub union(enum) IdentifierTarget {
    Binding: BindingTargetInfo,
    Dynamic: DynamicTargetInfo,
    MemberOf: MemberOfTargetInfo,
}

pub fn find_entry(entries: auto, key: auto): @TypeOf(entries[0].value)? {
    for (entry of entries) {
        if (entry.key == key) return entry.value;
    }
    return null;
}

pub fn sum_counts(counts: []u32) {
    let number: usize = 1;
    while (number < counts.len) : (number += 1) {
        counts[number] += counts[number - 1];
    }
}

pub fn order_by_number(
    allocator: std.mem.Allocator,
    list: auto,
    number_count: usize,
    number_of: auto,
): std.array_list.Managed(@TypeOf(list[0]))! {
    const Elem = @TypeOf(list[0]);
    let ordered = std.array_list.Managed(Elem).init(allocator);
    errdefer ordered.deinit();
    if (list.len == 0) return ordered;
    let places = std.array_list.Managed(u32).init(allocator);
    defer places.deinit();
    places.appendNTimes(0, number_count + 1)?;
    for (entry of list) {
        places.items[number_of(entry) + 1] += 1;
    }
    sum_counts(places.items);
    ordered.appendNTimes(list[0], list.len)?;
    for (entry of list) {
        const idx = number_of(entry);
        const place = places.items[idx];
        ordered.items[@as(usize, @intCast(place))] = entry;
        places.items[idx] = place + 1;
    }
    return ordered;
}

pub fn analyze_scopes(input: auto): ScopeAnalysis {
    return plan.analyze(input);
}

pub fn innermost_scope(lowering: auto): ScopeId {
    return lowering.scopes.innermost_scope();
}

pub fn local_position(lowering: auto, symbol: SymbolId): DeclaredType {
    return lowering.file.stored_position(BindingRef{ Symbol: symbol });
}

pub fn get_slot(lowering: auto, scope: ScopeId, slot: ScopeSlot): ValueId {
    return lowering.get_stored(BindingRef.slot(scope, slot));
}

pub fn set_slot(lowering: auto, scope: ScopeId, slot: ScopeSlot, value: ValueId) {
    lowering.set_stored(BindingRef.slot(scope, slot), value);
}

pub fn set_binding(lowering: auto, binding: Binding, name: Atom, value: ValueId) {
    lowering.store_binding(binding, name, value, null, true);
}

pub fn initialize_binding(lowering: auto, binding: Binding, name: Atom, value: ValueId) {
    bindings.initialize_binding(lowering, binding, name, value, null);
}
