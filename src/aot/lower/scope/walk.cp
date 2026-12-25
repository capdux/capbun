// Source: bun-v1.5.0 src/aot/lower/scope/walk.rs | Eco: decouple

import ir_keys from "../../ir/keys.cp";

pub const FunctionKey = ir_keys.FunctionKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const StmtId = u32;
pub const BindingRef = u64;
pub const ScopeSlot = u32;

pub enum Access { Read, Store }

pub struct WalkedFunctionId {
    raw: u32,
    static const MODULE_BODY = WalkedFunctionId{ raw: 0 };
    fn index(): usize { return usize(_.raw); }
    fn eql(other: WalkedFunctionId): bool { return _.raw == other.raw; }
}

pub enum Made {
    WhereDeclared, AtFirstRead, Never,
    fn is_late(): bool { return _ != .WhereDeclared; }
}

pub struct WalkedFunction {
    key: FunctionKey,
    creator: WalkedFunctionId?,
    created_at: u32,
    hoisted_to: ScopeId?,
    made: Made,
    is_laid_in_literal: bool,
}

pub struct Initialization {
    time: u32,
    precedes_hoisted_functions: bool,
    static const AT_SCOPE_ENTRY = Initialization{ time: 0, precedes_hoisted_functions: true };
    static const WITH_HOISTED_FUNCTIONS = Initialization{ time: 0, precedes_hoisted_functions: false };
}

pub struct EvalUse { function: WalkedFunctionId, binding: BindingRef, time: u32 }

pub union(enum) Runs {
    Always, Conditionally, InLoop: u32,
    fn enclosing_loop(): u32? {
        return switch (_) { .Always, .Conditionally => null, .InLoop index => index };
    }
}

pub struct DeclarationRead {
    symbol: SymbolId,
    function: FnId,
    owner: WalkedFunctionId,
    reader: WalkedFunctionId,
    runs: Runs,
    time: u32,
}

pub union(enum) ArgumentRead {
    Count,
    At: u32,
}

pub struct WalkedTry {
    statement: StmtId,
    boundary: ScopeId,
    function: WalkedFunctionId,
    parent: u32?,
    stored: std.array_list.Managed(BindingRef),
    size: u32,

    ~init() {
        _.stored.deinit();
    }
}

pub struct WalkedLoop {
    statement: StmtId,
    boundary: ScopeId,
    function: WalkedFunctionId,
    parent: u32?,
    entered_at: u32,
    outermost: u32,
    stored: std.array_list.Managed(BindingRef),
    symbols_stored_within: std.array_list.Managed(SymbolId),

    ~init() {
        _.stored.deinit();
        _.symbols_stored_within.deinit();
    }
}

pub struct MemberFnPair { member: MemberId, function: WalkedFunctionId }
pub struct FnBindingPair { function: WalkedFunctionId, binding: BindingRef }
pub struct FnRefPair { function: WalkedFunctionId, target: FnId }
pub struct CallByName { expr: ExprId, target: FnId }
pub struct SymbolFnPair { symbol: SymbolId, function: FnId }
pub struct NameHanded { symbol: SymbolId, function: FnId, time: u32 }
pub struct LoopClosure { stmt: StmtId, symbol: SymbolId }
pub struct StartSite { function: FnId, owner: WalkedFunctionId, time: u32 }
pub struct FnArgRead { function: WalkedFunctionId, read: ArgumentRead }
pub struct EvalUnderFile { function: WalkedFunctionId, time: u32 }
pub struct ScopeSlotPair { scope: ScopeId, slot: ScopeSlot }
pub struct ThisBindingPair { scope: ScopeId, needs_slot: bool }
pub struct SlotInitPair { scope: ScopeId, slot: ScopeSlot, time: u32 }
pub struct HoistedFnEntry { scope: ScopeId, symbol: SymbolId, function: FnId }
pub struct SymbolStoreEntry { symbol: SymbolId, expr: ExprId, function: WalkedFunctionId }

pub struct WrapperSlots {
    exports: u32,
    require: u32,
    module_obj: u32,
    filename: u32,
    dirname: u32,

    static fn default(): WrapperSlots {
        return WrapperSlots{ exports: 0, require: 0, module_obj: 0, filename: 0, dirname: 0 };
    }
}

pub union(enum) Wrapper {
    Gone,
    GoneButForFirstExports,
    Kept: WrapperSlots,

    fn has_parameters(): bool {
        return switch (_) {
            .Kept => true,
            else => false,
        };
    }

    fn slots(): WrapperSlots {
        return switch (_) {
            .Gone, .GoneButForFirstExports => WrapperSlots.default(),
            .Kept s => s,
        };
    }

    fn keeps_first_exports(): bool {
        return switch (_) {
            .GoneButForFirstExports => true,
            else => false,
        };
    }
}

pub struct ScopeWalk {
    functions: std.array_list.Managed(WalkedFunction),
    function_of_fn: std.array_list.Managed(WalkedFunctionId?),
    function_of_field: std.array_list.Managed(MemberFnPair),
    uses: std.array_list.Managed(FnBindingPair),
    use_counts: std.array_list.Managed(u8),
    function_references: std.array_list.Managed(FnRefPair),
    calls_by_name: std.array_list.Managed(CallByName),
    functions_calling_themselves: std.array_list.Managed(FnId),
    made_at_first_read: std.array_list.Managed(SymbolFnPair),
    functions_laid_in_literals: std.array_list.Managed(FnId),
    created_at_each_read: std.array_list.Managed(SymbolId),
    is_looked_at: std.array_list.Managed(bool),
    names_handed_to_declarations: std.array_list.Managed(NameHanded),
    functions_that_name_arguments: std.array_list.Managed(FnId),
    functions_that_name_arguments_once: std.array_list.Managed(FnId),
    functions_created_before_loops: std.array_list.Managed(LoopClosure),
    declaration_reads: std.array_list.Managed(DeclarationRead),
    declarations_read_by_every_run: std.array_list.Managed(SymbolId),
    makers_of_closures_in_every_run: std.array_list.Managed(WalkedFunctionId),
    sites_that_start: std.array_list.Managed(StartSite),
    names_called: std.array_list.Managed(SymbolId),
    argument_reads: std.array_list.Managed(FnArgRead),
    eval_uses: std.array_list.Managed(EvalUse),
    evals_under_names_of_file: std.array_list.Managed(EvalUnderFile),
    stored_slots: std.array_list.Managed(ScopeSlotPair),
    this_bindings: std.array_list.Managed(ThisBindingPair),
    symbol_initializations: std.array_list.Managed(Initialization?),
    is_initialized_conditionally: std.array_list.Managed(bool),
    slot_initializations: std.array_list.Managed(SlotInitPair),
    hoisted_functions: std.array_list.Managed(HoistedFnEntry),
    loops: std.array_list.Managed(WalkedLoop),
    tries: std.array_list.Managed(WalkedTry),
    symbol_stores: std.array_list.Managed(SymbolStoreEntry),
    last_store_times: std.array_list.Managed(u32),
    is_switch_scope: std.array_list.Managed(bool),
    is_repeated_scope: std.array_list.Managed(bool),
    eval_variable_scopes: std.array_list.Managed(ScopeId),
    parameter_eval_variable_scopes: std.array_list.Managed(ScopeId),
    wrapper: Wrapper,
    has_values_of_each_run: bool,

    static fn init(allocator: std.mem.Allocator): ScopeWalk {
        return ScopeWalk{
            functions: std.array_list.Managed(WalkedFunction).init(allocator),
            function_of_fn: std.array_list.Managed(WalkedFunctionId?).init(allocator),
            function_of_field: std.array_list.Managed(MemberFnPair).init(allocator),
            uses: std.array_list.Managed(FnBindingPair).init(allocator),
            use_counts: std.array_list.Managed(u8).init(allocator),
            function_references: std.array_list.Managed(FnRefPair).init(allocator),
            calls_by_name: std.array_list.Managed(CallByName).init(allocator),
            functions_calling_themselves: std.array_list.Managed(FnId).init(allocator),
            made_at_first_read: std.array_list.Managed(SymbolFnPair).init(allocator),
            functions_laid_in_literals: std.array_list.Managed(FnId).init(allocator),
            created_at_each_read: std.array_list.Managed(SymbolId).init(allocator),
            is_looked_at: std.array_list.Managed(bool).init(allocator),
            names_handed_to_declarations: std.array_list.Managed(NameHanded).init(allocator),
            functions_that_name_arguments: std.array_list.Managed(FnId).init(allocator),
            functions_that_name_arguments_once: std.array_list.Managed(FnId).init(allocator),
            functions_created_before_loops: std.array_list.Managed(LoopClosure).init(allocator),
            declaration_reads: std.array_list.Managed(DeclarationRead).init(allocator),
            declarations_read_by_every_run: std.array_list.Managed(SymbolId).init(allocator),
            makers_of_closures_in_every_run: std.array_list.Managed(WalkedFunctionId).init(allocator),
            sites_that_start: std.array_list.Managed(StartSite).init(allocator),
            names_called: std.array_list.Managed(SymbolId).init(allocator),
            argument_reads: std.array_list.Managed(FnArgRead).init(allocator),
            eval_uses: std.array_list.Managed(EvalUse).init(allocator),
            evals_under_names_of_file: std.array_list.Managed(EvalUnderFile).init(allocator),
            stored_slots: std.array_list.Managed(ScopeSlotPair).init(allocator),
            this_bindings: std.array_list.Managed(ThisBindingPair).init(allocator),
            symbol_initializations: std.array_list.Managed(Initialization?).init(allocator),
            is_initialized_conditionally: std.array_list.Managed(bool).init(allocator),
            slot_initializations: std.array_list.Managed(SlotInitPair).init(allocator),
            hoisted_functions: std.array_list.Managed(HoistedFnEntry).init(allocator),
            loops: std.array_list.Managed(WalkedLoop).init(allocator),
            tries: std.array_list.Managed(WalkedTry).init(allocator),
            symbol_stores: std.array_list.Managed(SymbolStoreEntry).init(allocator),
            last_store_times: std.array_list.Managed(u32).init(allocator),
            is_switch_scope: std.array_list.Managed(bool).init(allocator),
            is_repeated_scope: std.array_list.Managed(bool).init(allocator),
            eval_variable_scopes: std.array_list.Managed(ScopeId).init(allocator),
            parameter_eval_variable_scopes: std.array_list.Managed(ScopeId).init(allocator),
            wrapper: Wrapper.Gone,
            has_values_of_each_run: false,
        };
    }

    ~init() {
        for (*lp of _.loops.items) lp.~init();
        for (*tr of _.tries.items) tr.~init();
        _.functions.deinit();
        _.function_of_fn.deinit();
        _.function_of_field.deinit();
        _.uses.deinit();
        _.use_counts.deinit();
        _.function_references.deinit();
        _.calls_by_name.deinit();
        _.functions_calling_themselves.deinit();
        _.made_at_first_read.deinit();
        _.functions_laid_in_literals.deinit();
        _.created_at_each_read.deinit();
        _.is_looked_at.deinit();
        _.names_handed_to_declarations.deinit();
        _.functions_that_name_arguments.deinit();
        _.functions_that_name_arguments_once.deinit();
        _.functions_created_before_loops.deinit();
        _.declaration_reads.deinit();
        _.declarations_read_by_every_run.deinit();
        _.makers_of_closures_in_every_run.deinit();
        _.sites_that_start.deinit();
        _.names_called.deinit();
        _.argument_reads.deinit();
        _.eval_uses.deinit();
        _.evals_under_names_of_file.deinit();
        _.stored_slots.deinit();
        _.this_bindings.deinit();
        _.symbol_initializations.deinit();
        _.is_initialized_conditionally.deinit();
        _.slot_initializations.deinit();
        _.hoisted_functions.deinit();
        _.loops.deinit();
        _.tries.deinit();
        _.symbol_stores.deinit();
        _.last_store_times.deinit();
        _.is_switch_scope.deinit();
        _.is_repeated_scope.deinit();
        _.eval_variable_scopes.deinit();
        _.parameter_eval_variable_scopes.deinit();
    }
}

pub union(enum) WalkTask {
    Statement: StmtId,
    Expression: ExprId,
    MarkCreated: WalkedFunctionId,
    InitializeSymbol: SymbolId,
    InitializeParameter: SymbolId,
    InitializeSlot: ScopeSlotPair,
    EndStores: u32,
    EndDecoratedClass: u32,
    EndLoop: u32,
    EndTry: u32,
}

pub struct WalkContext {
    function: WalkedFunctionId,
    lexical_scope: ScopeId,
    runs: Runs,
    enclosing_try: u32?,
    is_in_closure: bool,

    fn conditional(): WalkContext {
        const next_runs: Runs = switch (_.runs) {
            .Always, .Conditionally => Runs.Conditionally,
            .InLoop index => Runs{ InLoop: index },
        };
        return WalkContext{
            function: _.function,
            lexical_scope: _.lexical_scope,
            runs: next_runs,
            enclosing_try: _.enclosing_try,
            is_in_closure: _.is_in_closure,
        };
    }
}

pub enum PatternRole {
    UnstoredVar,
    StoredVar,
    LexicalDeclaration,
    Parameter,
}
