// Source: bun-v1.5.0 src/aot/lower/mod.rs | Eco: decouple

pub import appended_pieces from "./appended_pieces.cp";
pub import async_function from "./async_function.cp";
pub import captures from "./captures.cp";
pub import class_mod from "./class.cp";
pub import commonjs from "./commonjs.cp";
pub import control from "./control.cp";
pub import convert from "./convert.cp";
pub import data from "./data.cp";
pub import decorators from "./decorators.cp";
pub import dispose from "./dispose.cp";
pub import exception from "./exception.cp";
pub import expected_result from "./expected_result.cp";
pub import function_mod from "./function.cp";
pub import function_types from "./function_types.cp";
pub import generator from "./generator.cp";
pub import iteration from "./iteration.cp";
pub import jsx from "./jsx.cp";
pub import known_function from "./known_function.cp";
pub import layouts from "./layouts.cp";
pub import member from "./member.cp";
pub import module_mod from "./module.cp";
pub import object from "./object.cp";
pub import operator from "./operator.cp";
pub import parameters from "./parameters.cp";
pub import pattern from "./pattern.cp";
pub import positions from "./positions.cp";
pub import private_names from "./private_names.cp";
pub import said_types from "./said_types.cp";
pub import scope from "./scope.cp";
pub import self_tail_calls from "./self_tail_calls.cp";
pub import statement from "./statement.cp";
pub import super_calls from "./super_calls.cp";
pub import switch_mod from "./switch.cp";
pub import tables from "./tables.cp";
pub import template from "./template.cp";
pub import types_mod from "./types.cp";
pub import typescript from "./typescript.cp";
pub import yield_star from "./yield_star.cp";

pub import call from "./call.cp";
pub import condition from "./condition.cp";
pub import context from "./context.cp";
pub import counted_places from "./counted_places.cp";
pub import definitions_of_getters from "./definitions_of_getters.cp";
pub import expression from "./expression.cp";
pub import fragment from "./fragment.cp";
pub import known_call from "./known_call.cp";
pub import parts from "./parts.cp";
pub import quoted_source from "./quoted_source.cp";

import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import diag_sink from "../diagnostics/sink.cp";

pub const MethodKind = ir_gen.MethodKind;
pub const FunctionId = ir_ids.FunctionId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const DiagnosticBuffer = diag_sink.DiagnosticBuffer;

pub const NamesCreatedOnExports = layouts.NamesCreatedOnExports;
pub const ObjectTypeKey = layouts.ObjectTypeKey;
pub const LeftOutDeclarations = module_mod.LeftOutDeclarations;
pub const LibraryFunctions = module_mod.LibraryFunctions;
pub const collect_library_functions = module_mod.collect_library_functions;
pub const lower_file_that_throws = module_mod.lower_file_that_throws;
pub const KeptBetweenWays = module_mod.KeptBetweenWays;
pub const find_file_that_asks_mock = module_mod.find_file_that_asks_mock;
pub const SaidTypes = said_types.SaidTypes;
pub const SharedTables = tables.SharedTables;
pub const TableLengths = tables.TableLengths;
pub const UnitTables = tables.UnitTables;
pub const TaskState = tables.TaskState;
pub const FamilyFacts = convert.FamilyFacts;
pub const last_token_position = positions.last_token_position;

pub const FileId = u32;
pub const FnId = u32;
pub const CheckerTypeId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct KnownHelpersLowered {
    functions: u64 = 0,
    calls: u64 = 0,
}

pub struct QueryStatistics {
    queries: u64 = 0,
    cache_hits: u64 = 0,
}

pub struct LoweredFile {
    fragment: *!?,
    diagnostics: DiagnosticBuffer,
    queries: QueryStatistics,
    known_helpers: KnownHelpersLowered,
    function_sources_reparsed: u64,
    written_function_names: std.array_list.Managed(u8),

    static fn init(
        allocator: std.mem.Allocator,
        fragment: *!?,
        diagnostics: DiagnosticBuffer,
        queries: QueryStatistics,
        known_helpers: KnownHelpersLowered,
        function_sources_reparsed: u64,
    ): LoweredFile {
        return LoweredFile{
            fragment: fragment,
            diagnostics: diagnostics,
            queries: queries,
            known_helpers: known_helpers,
            function_sources_reparsed: function_sources_reparsed,
            written_function_names: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.written_function_names.deinit();
    }
}

pub enum NotInParts {
    Discarded,
    Shared,
}

pub union(enum) InPartsResult {
    Lowered: LoweredFile,
    Failed: NotInParts,
}

pub fn lower_file(
    allocator: std.mem.Allocator,
    inputs: auto,
    checker: auto,
    file: FileId,
    parts: auto,
    parts_mod: auto,
    file_lowering_mod: auto,
): LoweredFile? {
    let task_state = tables.take_task_state(allocator, checker);
    const query_inputs = inputs.query_inputs();
    let lowered: LoweredFile? = null;
    if (queries := checker.begin_queries(file, query_inputs)) {
        defer checker.end_queries(queries);
        let handled = false;
        if (parts_val := parts) {
            if (in_parts := lower_in_parts(inputs, queries, file, &task_state, parts_val, parts_mod, file_lowering_mod)) {
                switch (in_parts) {
                    .Lowered result => {
                        lowered = result;
                        handled = true;
                    }
                    .Failed reason => {
                        if (reason == NotInParts.Discarded) {
                            lowered = null;
                            handled = true;
                        }
                    }
                }
            }
        }
        if (!handled) {
            lowered = lower_with_queries(
                inputs,
                queries,
                file,
                &task_state,
                file_lowering_mod,
                lower_function,
            );
        }
    }
    tables.put_back_task_state(checker, move task_state);
    return lowered;
}

pub fn lower_with_queries(
    inputs: auto,
    queries: auto,
    file: FileId,
    task: auto,
    file_lowering_mod: auto,
    lower_fn: auto,
): LoweredFile? {
    let lowering = file_lowering_mod.FileLowering.new(inputs, queries, file, task);
    lowering.refuse_invalid_regexp_literals();
    const roots = lowering.declare_module_roots();
    while (true) {
        lowering.queries.note_idle();
        if (lowering.queries.is_discarded()) {
            lowering.abandon();
            return null;
        }
        const next_fn = lowering.take_next_function();
        if (next_fn == null) {
            break;
        }
        unsafe {
            lowering.repin_reading_task();
        }
        lower_fn(&lowering, next_fn.?);
    }
    lowering.define_missing_factories();
    lowering.define_remaining_layouts();
    const module_frag = lowering.finish_module(roots);
    lowering.define_signatures();
    return lowering.finish(module_frag);
}

fn lower_in_parts(
    inputs: auto,
    queries: auto,
    file: FileId,
    task: auto,
    visit: auto,
    parts_mod: auto,
    file_lowering_mod: auto,
): InPartsResult? {
    const planned = parts_mod.plan_parts(inputs, queries, file);
    if (planned == null) {
        return null;
    }
    const plan = planned.?;
    const can_be_lowered_in_parts = parts_mod.infer_types_for_all_parts(inputs, queries, plan);
    if (queries.is_discarded()) {
        return InPartsResult{ Failed: NotInParts.Discarded };
    }
    if (!can_be_lowered_in_parts) {
        return null;
    }
    const prepared = parts_mod.prepare_parts(inputs, queries, plan, visit);
    if (prepared == null) {
        queries.end_sharing_indexes();
        queries.discard();
        return InPartsResult{ Failed: NotInParts.Discarded };
    }
    const prep = prepared.?;
    let lowering = file_lowering_mod.FileLowering.new_sharing(inputs, queries, file, task, prep.scopes, null);
    lowering.begin_trunk(plan);
    lowering.refuse_invalid_regexp_literals();
    const roots = lowering.declare_module_roots();
    if (!lower_queued_functions(&lowering)) {
        lowering.queries.end_sharing_indexes();
        lowering.abandon();
        return InPartsResult{ Failed: NotInParts.Discarded };
    }
    if (reason := lowering.lower_parts(visit, prep.indexes)) {
        lowering.abandon();
        return InPartsResult{ Failed: reason };
    }
    if (!lower_queued_functions(&lowering)) {
        lowering.abandon();
        return InPartsResult{ Failed: NotInParts.Discarded };
    }
    lowering.define_missing_factories();
    const module_frag = lowering.finish_module(roots);
    lowering.define_signatures();
    return InPartsResult{ Lowered: lowering.finish(module_frag) };
}

pub fn lower_queued_functions(file_lowering: auto): bool {
    while (true) {
        file_lowering.queries.note_idle();
        if (file_lowering.queries.is_discarded()) {
            return false;
        }
        const next_fn = file_lowering.take_next_function();
        if (next_fn == null) {
            return true;
        }
        unsafe {
            file_lowering.repin_reading_task();
        }
        lower_function(file_lowering, next_fn.?);
    }
}

pub fn lower_function(file_lowering: auto, function: FunctionId) {
    switch (file_lowering.function_key(function)) {
        .ModuleBody => file_lowering.lower_module_body(function),
        .WrappedModuleBody => file_lowering.lower_wrapped_body(function),
        .FacadeBody => file_lowering.lower_facade_body(function),
        .CheckBody => file_lowering.lower_check_body(function),
        .Instantiation => file_lowering.lower_instantiation(function),
        .Source source => lower_source_body(file_lowering, function, source.function),
        .Signature, .ClassSignature => unreachable,
        .ImplicitConstructor cls => file_lowering.lower_implicit_constructor(function, cls.class),
        .InstanceInitializer cls => file_lowering.lower_initializer(function, cls.class, .Instance),
        .StaticInitializer cls => file_lowering.lower_initializer(function, cls.class, .Static),
        .AccessorGetter acc => file_lowering.lower_accessor_function(function, acc.member, MethodKind.Getter),
        .AccessorSetter acc => file_lowering.lower_accessor_function(function, acc.member, MethodKind.Setter),
        .PrivateNameTest pnt => file_lowering.lower_private_name_test(function, pnt.member),
        .ModuleRequest req => file_lowering.lower_module_request(function, req.call),
        .CopiedGetter cg => file_lowering.lower_copied_getter(function, cg.helper, cg.getter),
        .PrototypeMaker, .ExportSetter => file_lowering.lower_function_that_does_nothing(function),
    }
}

fn lower_source_body(file_lowering: auto, function: FunctionId, source: FnId) {
    const written = FunctionRef{
        file: file_lowering.file,
        function: source,
    };
    if (file_lowering.inputs.library_functions.is_left_out(written)) {
        file_lowering.lower_left_out_function(function);
        return;
    }
    const modules = file_lowering.inputs.modules;
    if (modules.inner_module(file_lowering.file, source) != null) {
        file_lowering.lower_inner_module_body(function, source);
        return;
    }
    switch (file_lowering.hir.runtime_function_kind(source)) {
        .Constructor => file_lowering.lower_constructor(function, source),
        else => file_lowering.lower_source_function(function, source),
    }
}
