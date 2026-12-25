// Source: bun-v1.5.0 src/aot/lower/module/loads.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const RuntimeModule = builtin_id.RuntimeModule;
pub const ImportPhase = ir_generated.ImportPhase;
pub const ModuleKind = ir_generated.ModuleKind;
pub const ModuleRequestKind = ir_generated.ModuleRequestKind;
pub const BlockId = ir_ids.BlockId;
pub const ModuleFailureId = ir_ids.ModuleFailureId;
pub const ModuleId = ir_ids.ModuleId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const CallId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const ImportEqualsId = u32;
pub const LocalVariable = u32;
pub const SymbolId = u32;

pub enum ModuleOperation: u8 {
    Require,
    RequireResolve,
    ImportMetaResolve,
}

pub enum SiteCall: u8 {
    SkipsCache,
    AsWritten,
    ReadByTranspiler,
    /// An arm of the name is for the transpiler alone.
    ArmReadByTranspiler,
}

pub struct ComputedImportLoad {
    options: ValueId? = null,
    phase: ImportPhase? = null,
}

pub union(enum) ComputedLoad {
    Require: SiteCall,
    Import: ComputedImportLoad,
    Resolve,
}

pub enum ResolveGoal: u8 {
    Path,
    PathForRequire,
    Url,
}

pub struct KnownOfName {
    all_names_are_known: bool = false,
    names_no_library_module: bool = false,
}

pub enum ResolvedForm: u8 {
    Path,
    Url,
    UrlObject,
}

pub enum RequireCallForm: u8 {
    Direct,
    Call,
    Apply,
}

pub struct SpelledModule {
    spelling: Atom,
    module_kind: u8,
    module_id: u32,
    is_left_to_loader: bool,

    fn eql(other: SpelledModule): bool {
        return _.spelling == other.spelling
            && _.module_kind == other.module_kind
            && _.module_id == other.module_id
            && _.is_left_to_loader == other.is_left_to_loader;
    }
}

pub struct SpelledModuleList {
    items: std.array_list.Managed(SpelledModule),
    static fn init(allocator: std.mem.Allocator): SpelledModuleList {
        return SpelledModuleList{ items: std.array_list.Managed(SpelledModule).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn contains(target: SpelledModule): bool {
        for (entry of _.items.items) { if (entry.eql(target)) return true; }
        return false;
    }
}

pub struct AnswersOfResolver {
    form: ResolvedForm,
    spelled_modules: []const SpelledModule,
    known_of_name: KnownOfName,
}

pub union(enum) CalleeKnowledge {
    Unresolved,
    Bound,
    Expected: BuiltinId,
}

pub union(enum) NodeBuiltin {
    InProgram,
    LeftToHost: []const u8,
}

pub struct NameLookedUpInCache {
    text: ValueId,
    node_builtin: NodeBuiltin? = null,
}

pub struct PlannedSite {
    target_kind: u8,
    target_id: u32,
    is_bare: bool,
    records: bool,
    is_from_created_require: bool,
    yields_value: bool,
}

pub struct AnsweredSite {
    specifier_kind: u8,
    specifier_atom: Atom,
    specifier_prefix: Atom,
    specifier_suffix: Atom,
    specifier_node: ExprId,
    answer_kind: u8,
    answer_module_kind: u8,
    answer_module_id: u32,
    answer_failure: ModuleFailureId,
    plan: PlannedSite? = null,
    resolved_from: FileId? = null,
    form: SiteCall,
    maker_of_asked_require: FileId? = null,

    fn inOneArm(is_other_arm_read: bool): AnsweredSite {
        let updated_plan = _.plan;
        if (p := _.plan) {
            updated_plan = PlannedSite{
                target_kind: p.target_kind,
                target_id: p.target_id,
                is_bare: false,
                records: p.records,
                is_from_created_require: p.is_from_created_require,
                yields_value: p.yields_value || is_other_arm_read,
            };
        }
        return AnsweredSite{
            specifier_kind: _.specifier_kind,
            specifier_atom: _.specifier_atom,
            specifier_prefix: _.specifier_prefix,
            specifier_suffix: _.specifier_suffix,
            specifier_node: _.specifier_node,
            answer_kind: _.answer_kind,
            answer_module_kind: _.answer_module_kind,
            answer_module_id: _.answer_module_id,
            answer_failure: _.answer_failure,
            plan: updated_plan,
            resolved_from: _.resolved_from,
            form: _.form,
            maker_of_asked_require: _.maker_of_asked_require,
        };
    }
}

pub enum ReceiverTestKind: u8 {
    IsFilled,
    IsTruthy,
    IsRequireOf,
}

pub struct ReceiverTest {
    kind: ReceiverTestKind,
    exporter: FileId = 0,
}

pub struct MethodCalleeTest {
    expected: BuiltinId,
    form: RequireCallForm,
    own_require_kind: u8,
    of_receiver: ReceiverTest,
}

pub union(enum) CalleeTest {
    Expected: BuiltinId,
    IsFilled,
    IsTruthy,
    IsRequireOf: FileId,
    Method: MethodCalleeTest,
    IsMadeIn: FileId,
    IsMadeForPathIn: FileId,
}

pub struct QuestionIsPath {
    place: usize,
    path: Atom,
}

pub union(enum) QuestionOnBase {
    IsInOwnFolder: usize,
    IsPath: QuestionIsPath,
}

pub struct PathTest {
    as_written: BlockId,
    other: BlockId,
    written: StringId,
}

pub struct BlockPair {
    first: BlockId,
    second: BlockId,
}

pub struct OwnedByteBuf {
    bytes: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator): OwnedByteBuf {
        return OwnedByteBuf{ bytes: std.array_list.Managed(u8).init(allocator) };
    }
    ~init() { _.bytes.deinit(); }
}

pub struct PathCaseEntry {
    path: OwnedByteBuf,
    arm: BlockId,
    ~init() { _.path.~init(); }
}

pub struct PathCaseList {
    items: std.array_list.Managed(PathCaseEntry),
    static fn init(allocator: std.mem.Allocator): PathCaseList {
        return PathCaseList{ items: std.array_list.Managed(PathCaseEntry).init(allocator) };
    }
    ~init() {
        for (*entry of _.items.items) { entry.~init(); }
        _.items.deinit();
    }
}

pub struct StandsForEntry {
    text: OwnedByteBuf,
    module_kind: u8,
    module_id: u32,
    ambiguous: bool,
    ~init() { _.text.~init(); }
}

pub struct StandsForMap {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(StandsForEntry),

    static fn init(allocator: std.mem.Allocator): StandsForMap {
        return StandsForMap{
            allocator: allocator,
            entries: std.array_list.Managed(StandsForEntry).init(allocator),
        };
    }

    ~init() {
        for (*entry of _.entries.items) { entry.~init(); }
        _.entries.deinit();
    }

    fn record(*_, text: []const u8, mod_kind: u8, mod_id: u32)! {
        for (*entry of _.entries.items) {
            if (std.mem.eql(u8, entry.text.bytes.items, text)) {
                if (!entry.ambiguous && (entry.module_kind != mod_kind || entry.module_id != mod_id)) {
                    entry.ambiguous = true;
                }
                return;
            }
        }
        let buf = OwnedByteBuf.init(_.allocator);
        errdefer buf.~init();
        buf.bytes.appendSlice(text)?;
        _.entries.append(StandsForEntry{
            text: move buf,
            module_kind: mod_kind,
            module_id: mod_id,
            ambiguous: false,
        })?;
    }

    fn isUnique(text: []const u8): bool {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.text.bytes.items, text)) return !entry.ambiguous;
        }
        return false;
    }
}

pub const SPECIFIER_CONSTANT: u8 = 0;
pub const SPECIFIER_PATTERN: u8 = 1;
pub const SPECIFIER_ONE_OF: u8 = 2;
pub const SPECIFIER_UNKNOWN: u8 = 3;

pub const ANSWER_MODULE: u8 = 0;
pub const ANSWER_COMPUTED: u8 = 1;
pub const ANSWER_ERASED: u8 = 2;
pub const ANSWER_FAILED: u8 = 3;

pub const OWN_REQ_OF_FILE: u8 = 0;
pub const OWN_REQ_OF_OTHER_FILE: u8 = 1;
pub const OWN_REQ_MADE: u8 = 2;
pub const OWN_REQ_MADE_FOR_PATH: u8 = 3;
pub const OWN_REQ_MADE_FOR_CHOICE: u8 = 4;
pub const OWN_REQ_MADE_IN_OTHER_FILE: u8 = 5;

pub fn createPlan(site_opt: auto, is_from_created_require: bool, yields_value: bool): PlannedSite? {
    if (site_opt == null) return null;
    switch (site_opt.?) {
        .Evaluate ev => return PlannedSite{
            target_kind: ev.target_kind,
            target_id: ev.target_id,
            is_bare: ev.is_bare,
            records: ev.records,
            is_from_created_require: is_from_created_require,
            yields_value: yields_value,
        },
        .AsToday => return null,
    }
}

/// Classify a module call callee as unresolved, statically bound, or expected builtin.
pub fn classifyCallee(file: auto, callee_raw: ExprId): CalleeKnowledge {
    const callee = file.skip_type_syntax(callee_raw);
    const callee_path_opt = file.builtins.builtin_path_of_expr(callee);
    if (callee_path_opt == null) return .Unresolved;
    const callee_path = callee_path_opt.?;

    const is_require = file.find_module_printed_as_require(callee) != null;
    let root = callee;
    if (!is_require) {
        if (member := file.hir.member_key(callee)) {
            root = file.skip_type_syntax(member.object);
        }
    }
    const root_path_opt = file.builtins.builtin_path_of_expr(root);
    if (root_path_opt == null) return .Unresolved;
    const root_path = root_path_opt.?;

    let may_member_be_replaced = false;
    switch (file.hir.exprAt(root).kind) {
        .ImportMeta => may_member_be_replaced = file.bound.import_meta_may_be_modified(),
        else => {
            may_member_be_replaced = root != callee
                && root_path.id == BuiltinId.ModuleRequire
                && file.may_require_get_members();
        },
    }
    const is_ident_root = switch (file.hir.exprAt(root).kind) { .Ident => true, else => false };
    const is_sym_root = switch (file.bound.binding(root)) { .Symbol => true, else => false };
    const may_holder_be_replaced = is_ident_root
        && is_sym_root
        && file.inputs.modules.holds_replaceable_variable(file.file);

    switch (file.builtin_scope(root_path.id)) {
        .Realm => return CalleeKnowledge{ Expected: callee_path.id },
        .Module => {
            if (may_member_be_replaced || may_holder_be_replaced) {
                return CalleeKnowledge{ Expected: callee_path.id };
            }
            switch (file.inputs.modules.kind(file.file)) {
                .CommonJs => {
                    switch (root_path.mutability) {
                        .AlwaysLocked => return .Bound,
                        .ConstantUnlessWritten, .ChangesOnItsOwn => return CalleeKnowledge{ Expected: callee_path.id },
                    }
                },
                .SourceText, .Data, .RuntimeSource => return .Bound,
                .Runtime, .External => unreachable,
            }
        },
    }
}

/// If `specifier` is a conditional tree whose leaves are all constant strings in `spelled_modules`, return the unique list.
pub fn findModulesOfEveryValue(
    allocator: std.mem.Allocator,
    file: auto,
    specifier: ExprId,
    spelled_modules: []const SpelledModule,
): SpelledModuleList?! {
    const hir = file.hir;
    if (hir.is_none_expr(specifier)) return null;
    const root = file.skip_type_syntax(specifier);
    const is_cond = switch (hir.exprAt(root).kind) { .Cond => true, else => false };
    if (!is_cond) return null;

    let modules = SpelledModuleList.init(allocator);
    errdefer modules.~init();
    let stack = std.array_list.Managed(ExprId).init(allocator);
    defer stack.deinit();
    stack.append(root)?;

    while (stack.items.len > 0) {
        const alternative_raw = stack.items[stack.items.len - 1];
        stack.items.len -= 1;
        const alternative = file.skip_type_syntax(alternative_raw);
        switch (hir.exprAt(alternative).kind) {
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                stack.append(branches.no)?;
                stack.append(branches.yes)?;
                continue;
            },
            else => {},
        }
        const text_opt = findConstantText(file, alternative);
        if (text_opt == null) {
            modules.~init();
            return null;
        }
        const text = text_opt.?;
        let found_spelled: SpelledModule? = null;
        for (it of spelled_modules) {
            if (it.spelling == text) {
                found_spelled = it;
                break;
            }
        }
        if (found_spelled == null) {
            modules.~init();
            return null;
        }
        if (!modules.contains(found_spelled.?)) {
            modules.items.append(found_spelled.?)?;
        }
    }
    return move modules;
}

/// Extract a compile-time constant string atom from `expression` if available.
pub fn findConstantText(file: auto, expression: ExprId): Atom? {
    return file.decisions().constant_string(file.hir, expression);
}

/// True when `answer` resolves to an uncompiled external module and `argument` is a path from own directory.
pub fn isWholePathForLoader(file: auto, answer: auto, argument: ExprId): bool {
    const module_opt = switch (answer) { .Module m => m, else => return false };
    return !file.hir.is_none_expr(argument)
        && file.inputs.modules.external_kind_is_uncompiled_code(module_opt)
        && file.is_path_from_own_directory(argument);
}

/// True when `name` is the on-disk path of a file left outside the bundle.
pub fn isPathOfFileLeftOnDisk(file: auto, name: Atom, module_ref: auto): bool {
    const name_bytes = file.queries.atom_bytes(name);
    switch (module_ref) {
        .File f => return file.inputs.sources.is_path_of_file_left_on_disk(name_bytes, f),
        else => return false,
    }
}

/// True when `name` is a `bun:`-prefixed builtin that only the transpiler rewrites.
pub fn isNameForTranspilerAlone(file: auto, name: Atom): bool {
    return file.bun_prefixed_builtin(file.queries.atom_bytes(name)) != null;
}

/// Resolved builtin module name and alias info returned by `builtinNamed`.
pub struct BuiltinNamedInfo {
    name: []const u8,
    is_node_builtin: bool,
    alias_path: []const u8,
}

/// Compact module reference `(kind, id)` returned by `findRequiredJsxModule`.
pub struct ModuleRefHandle {
    kind: u8,
    id: u32,
}

/// Return the builtin module name as requested when it resolves to a Node builtin alias.
pub fn builtinNameAsAsked(file: auto, name: Atom, module_ref: auto): ([]const u8)? {
    const pair_opt = builtinNamed(file, name, module_ref);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    if (pair.is_node_builtin) return pair.name;
    return null;
}

/// True when both the callee and specifier expression are statically read by the transpiler.
pub fn isReadByTranspiler(file: auto, callee: ExprId, name: ExprId): bool {
    return isCalleeReadByTranspiler(file, callee) && isNameReadByTranspiler(file, name);
}

/// True when `name` is a conditional expression with at least one arm that only the transpiler understands.
pub fn hasArmForTranspilerAlone(file: auto, name: ExprId): bool {
    if (file.hir.is_none_expr(name)) return false;
    const inner = file.hir.skip_type_assertions(name);
    const is_choice = switch (file.hir.exprAt(inner).kind) { .Cond => true, else => false };
    if (!is_choice || isNameReadByTranspiler(file, name)) return false;
    for (arm of file.find_names_folded_by_transpiler(name)) {
        if (isNameForTranspilerAlone(file, arm)) return true;
    }
    return false;
}

/// Return the transpiler-rewritten builtin name for a single conditional arm if eligible.
pub fn findNamePrintedByTranspiler(file: auto, arm: ExprId, joins_texts: bool): ([]const u8)? {
    const is_one_text = switch (file.hir.exprAt(arm).kind) {
        .String => true,
        .Template tpl => tpl.exprs.len == 0,
        else => false,
    };
    if (!(joins_texts || is_one_text) || !file.decisions().is_constant_under_minify_syntax(file.hir, arm)) {
        return null;
    }
    const text_opt = findConstantText(file, arm);
    if (text_opt == null) return null;
    return file.bun_prefixed_builtin(file.queries.atom_bytes(text_opt.?));
}

/// True when `callee` (unwrapping comma sequences) is `require` or a module printed as `require`.
pub fn isCalleeReadByTranspiler(file: auto, callee_raw: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let callee = hir.skip_type_assertions(callee_raw);
    while (true) {
        switch (hir.exprAt(callee).kind) {
            .Binary bin => {
                if (bin.is_comma_op()) {
                    callee = hir.skip_type_assertions(bin.right);
                    continue;
                }
                break;
            },
            else => break,
        }
    }
    const is_ident = switch (hir.exprAt(callee).kind) { .Ident => true, else => false };
    const is_require_of_file = is_ident && bound.is_commonjs_require(callee);
    return is_require_of_file || file.find_module_printed_as_require(callee) != null;
}

/// Recursively check whether `name` is constant under minify-syntax or a conditional of such names.
pub fn isNameReadByTranspiler(file: auto, name_raw: ExprId): bool {
    const name = file.hir.skip_type_assertions(name_raw);
    if (file.decisions().is_constant_under_minify_syntax(file.hir, name)) return true;
    switch (file.hir.exprAt(name).kind) {
        .Cond cond => {
            const branches = file.hir.branches(cond.branches);
            return isNameReadByTranspiler(file, branches.yes) && isNameReadByTranspiler(file, branches.no);
        },
        else => return false,
    }
}

/// Resolve a runtime/external module spelling to its canonical name and builtin alias.
pub fn builtinNamed(file: auto, name: Atom, module_ref: auto): BuiltinNamedInfo? {
    const res_opt = file.resolve_builtin_named(name, module_ref);
    if (res_opt == null) return null;
    const res = res_opt.?;
    return BuiltinNamedInfo{
        name: res.name,
        is_node_builtin: res.alias.is_node_builtin(),
        alias_path: res.alias.path_bytes(),
    };
}

/// Lower a dynamic `import(...)` call, accounting for evaluator replacement hooks.
pub fn lowerImportCall(allocator: std.mem.Allocator, lowering: auto, call: ExprId, args: auto): ValueId! {
    const replaced = lowering.file.hir.replaced_evaluation(call);
    if (lowering.file.inputs.may_replace_evaluators) {
        if (rep := replaced) {
            const ctx = lowering.enter_in_place_of_evaluation(rep);
            const result = lowerWrittenImport(allocator, lowering, call, args)?;
            return lowering.finish_in_place_of_evaluation(ctx, result);
        }
    }
    return lowerWrittenImport(allocator, lowering, call, args);
}

/// What `await import("bun")` gives. Nobody but the await takes the promise, so the object is in no promise.
/// `await import("node:fs")` gives the namespace that an import statement names, once the module has run.
pub fn lowerAwaitOfImport(lowering: auto, operand: ExprId): ValueId? {
    const hir = lowering.file.hir;
    const call = hir.skip_type_assertions(operand);
    const args = switch (hir.exprAt(call).kind) {
        .ImportCall ic => ic.args,
        else => return null,
    };
    const position = hir.exprAt(call).pos;
    if (args.len != 1 || hir.replaces_evaluation(position) || hir.replaced_evaluation(call) != null) {
        return null;
    }
    const modules = lowering.file.inputs.modules;
    const answer = modules.site_answer_import_call(lowering.file.file, call);
    const module = switch (answer) { .Module m => m, else => return null };
    const decisions = lowering.file.decisions();
    const obj_opt = findObjectReplacingNamespace(hir, decisions, args, module);
    if (obj_opt == null) {
        const name = hir.skip_type_assertions(hir.id_at(args, 0));
        const is_of_library = switch (modules.interop(module).kind) {
            .Runtime, .RuntimeSource => true,
            else => false,
        };
        if (!is_of_library || modules.runs_tests() || !decisions.is_constant_under_minify_syntax(hir, name)) {
            return null;
        }
        lowering.set_position(position);
        const promise = emitImportOfModule(lowering, args, module, null);
        lowering.emit_await(promise);
        return lowering.emit_namespace_asked_by_name(module);
    }
    lowering.set_position(position);
    const nothing = lowering.builder.@"undefined"();
    lowering.emit_await(nothing);
    return lowering.emit_builtin_import(obj_opt.?, null);
}

/// Lower a written `import(specifier, options)` expression for all four `SiteAnswer` cases.
pub fn lowerWrittenImport(allocator: std.mem.Allocator, lowering: auto, call: ExprId, args: auto): ValueId! {
    const hir = lowering.file.hir;
    const position = hir.exprAt(call).pos;
    if (hir.replaces_evaluation(position)) {
        const callee = hir.replaced_callee_position(position);
        lowering.set_position(callee);
        if (hir.text_starts_with(callee, "eval")) {
            lowering.emit_test_of_replaced_callee_eval();
        }
        lowering.builder.check_evaluation(false);
    }
    const modules = lowering.file.inputs.modules;
    const phase = hir.phase_of_written_import_call(call);
    const raw_answer = modules.site_answer_import_call(lowering.file.file, call);
    const analysis = &lowering.file.compiled.analysis;
    const site_opt = analysis.import_site_index_import_call(call);
    let is_left_to_loader = false;
    if (p := phase) {
        if (p == .Source) {
            if (site_idx := site_opt) {
                is_left_to_loader = analysis.has_unread_options(hir, site_idx);
            }
        }
    }
    const answer = if (is_left_to_loader) modules.computed_all_answer() else raw_answer;

    switch (answer) {
        .Module module => {
            const first: ExprId? = if (args.len > 0) hir.id_at(args, 0) else null;
            const specifier = lowerComputedSpecifier(lowering, answer, first);
            let options: ValueId? = null;
            if (args.len > 1) {
                options = lowering.lower_expression(hir.id_at(args, 1));
            }
            const effect_start: usize = if (options != null) 2 else 1;
            lowerArgumentsForEffect(lowering, args, effect_start);
            lowering.set_position(position);
            if (text := specifier) {
                if (node := first) {
                    if (isWholePathForLoader(lowering.file, answer, node)) {
                        return emitImportByName(lowering, text, options, phase, KnownOfName{});
                    }
                }
            }
            const effective_options: ValueId? = if (phase == null) options else null;
            let test_opt: PathTest? = null;
            if (text := specifier) {
                if (node := first) {
                    const written = lowering.file.decisions().specifier(node);
                    test_opt = branchOnPathMadeByCall(allocator, lowering, written, node, text)?;
                }
            }
            if (test_opt == null) {
                return emitImportOfModule(lowering, args, module, effective_options);
            }
            const test_val = test_opt.?;
            const result = lowering.builder.create_variable(null);
            const done = lowering.create_block();
            lowering.continue_in(test_val.as_written);
            const loaded = emitImportOfModule(lowering, args, module, effective_options);
            lowering.builder.write_variable(result, loaded);
            lowering.jump(done);

            lowering.continue_in(test_val.other);
            const err_val = emitRefusalOfOtherPath(lowering, test_val.written, "ERR_MODULE_NOT_FOUND");
            const rejected = emitImportRejectedByLoader(lowering, err_val);
            lowering.builder.write_variable(result, rejected);
            lowering.jump(done);

            lowering.continue_in(done);
            return lowering.builder.read_variable(result);
        },
        .Computed candidates => {
            const node: ExprId = if (args.len > 0) hir.id_at(args, 0) else hir.none_expr();
            let specifier = lowering.builder.@"undefined"();
            if (hasArmForTranspilerAlone(lowering.file, node)) {
                specifier = lowerNameAsTranspilerPrintsIt(lowering, node, true);
            } else if (!hir.is_none_expr(node)) {
                specifier = lowering.lower_expression(node);
            }
            let options: ValueId? = null;
            if (args.len > 1) {
                options = lowering.lower_expression(hir.id_at(args, 1));
            }
            lowerArgumentsForEffect(lowering, args, 2);
            lowering.set_position(position);
            const referrer = lowering.file.module_id();
            const load = ComputedLoad{ Import: ComputedImportLoad{ options: options, phase: phase } };
            const written = if (site_idx := site_opt)
                analysis.import_sites[site_idx].specifier
            else
                analysis.unknown_specifier();
            const is_choice = analysis.all_alternatives_constant(written);
            if (options == null || phase != null || (is_choice && !modules.runs_tests())) {
                return emitComputedLoad(allocator, lowering, load, referrer, node, written, specifier, candidates);
            }
            const path_check = prepareBehindTestOfName(allocator, lowering, load, node, written, specifier)?;
            const dyn_loaded = lowering.builder.import_dynamic(specifier, options, referrer, false, path_check.is_path_alone);
            return finishBehindTestOfName(lowering, path_check, dyn_loaded);
        },
        .Erased => {
            lowerArgumentsForEffect(lowering, args, 0);
            lowering.set_position(position);
            return lowering.builder.@"undefined"();
        },
        .Failed failure => {
            if (args.len >= 2) {
                const specifier = lowering.lower_expression(hir.id_at(args, 0));
                const options = lowering.lower_expression(hir.id_at(args, 1));
                lowerArgumentsForEffect(lowering, args, 2);
                lowering.set_position(position);
                return emitImportByName(lowering, specifier, options, phase, KnownOfName{});
            }
            if (args.len >= 1) {
                if (site_idx := site_opt) {
                    if (const_name := analysis.constant_specifier_of(site_idx)) {
                        if (modules.is_name_without_code_that_mocks_give(const_name)) {
                            const specifier = lowering.lower_expression(hir.id_at(args, 0));
                            lowerArgumentsForEffect(lowering, args, 1);
                            lowering.set_position(position);
                            return emitImportByName(lowering, specifier, null, phase, KnownOfName{});
                        }
                    }
                }
            }
            lowerArgumentsForEffect(lowering, args, 0);
            lowering.set_position(position);
            return emitRejectedImport(lowering, failure);
        },
    }
}

/// Emit a dynamic import for a statically resolved `module`.
pub fn emitImportOfModule(lowering: auto, arguments: auto, module: auto, options: ValueId?): ValueId {
    const decisions = lowering.file.decisions();
    if (object := findObjectReplacingNamespace(lowering.file.hir, decisions, arguments, module)) {
        const value = lowering.emit_builtin_import(object, null);
        return emitSettledPromise(lowering, BuiltinId.PromiseResolve, value);
    }
    if (lowering.file.inputs.modules.external_kind_is_host_value(module)) {
        if (spec_atom := lowering.file.external_specifier_of(module)) {
            const spec_id = lowering.file.intern_native_atom(spec_atom);
            const spec_val = lowering.builder.string(spec_id);
            const referrer = lowering.file.module_id();
            return lowering.builder.import_dynamic(spec_val, options, referrer, false, false);
        }
    }
    return emitImportThroughFacade(lowering, module, options);
}

/// Emit a dynamic import by runtime specifier value, dispatching on `ImportPhase`.
pub fn emitImportByName(
    lowering: auto,
    specifier: ValueId,
    options: ValueId?,
    phase: ImportPhase?,
    known: KnownOfName,
): ValueId {
    let helper_opt: BuiltinId? = null;
    if (p := phase) {
        switch (p) {
            .Source => helper_opt = BuiltinId.CompilerHelpersImportSourceByName,
            .Defer => helper_opt = BuiltinId.CompilerHelpersImportDeferredByName,
            .Evaluation => {},
        }
    }
    if (helper_opt == null) {
        const referrer = lowering.file.module_id();
        return lowering.builder.import_dynamic(
            specifier,
            options,
            referrer,
            known.all_names_are_known,
            known.names_no_library_module,
        );
    }
    const eff_opts = options ?? lowering.builder.@"undefined"();
    const referrer = emitText(lowering, lowering.file.inputs.sources.public_path(lowering.file.file));
    const call_args: [3]ValueId = [specifier, eff_opts, referrer];
    return lowering.emit_builtin_call(helper_opt.?, call_args[0..3]);
}

/// Emit an import of `module` through its facade module if one exists.
pub fn emitImportThroughFacade(lowering: auto, module: auto, options_raw: ValueId?): ValueId {
    const modules = lowering.file.inputs.modules;
    let options = options_raw;
    if (options == null && modules.may_typed_form_answer_import(module)) {
        options = lowering.builder.@"undefined"();
    }
    const target = modules.facade(module) ?? module;
    const mod_id = lowering.file.fragment.declare_module(target);
    const referrer = lowering.file.module_id();
    return lowering.builder.import_module(mod_id, options, referrer);
}

/// Memoized check for whether the current file names any library modules in loader expressions.
pub fn findWhetherFileNamesLibraryModules(lowering: auto): bool {
    if (known := lowering.does_file_name_library_modules) return known;
    const files = lowering.file.queries.files();
    const file_id = lowering.file.file;
    lowering.file.resolve_loads_through_imported_loaders(files, file_id);
    const names_some = lowering.file.parsed_source_has_named_modules(files, file_id);
    lowering.does_file_name_library_modules = names_some;
    return names_some;
}

/// Entry point to lower a call expression if it is a module load/resolve/createRequire site.
pub fn tryLowerModuleCall(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    chain_exit: BlockId?,
): ValueId?! {
    const of_enclosing_site = lowering.created_require_of_site;
    lowering.created_require_of_site = null;
    const lowered = tryLowerModuleCallOfSite(allocator, lowering, call, chain_exit)?;
    lowering.created_require_of_site = of_enclosing_site;
    return lowered;
}

/// Record the lowered callee value if the current site expects a `CreatedRequire::Callee`.
pub fn didLowerCalleeOfSite(lowering: auto, callee: ValueId) {
    if (cr := lowering.created_require_of_site) {
        switch (cr) {
            .Callee => lowering.created_require_of_site = lowering.make_created_require_value(callee),
            else => {},
        }
    }
}

/// Core dispatcher for module call sites (`require`, `require.resolve`, `import.meta.resolve`, `createRequire`, etc.).
pub fn tryLowerModuleCallOfSite(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    chain_exit: BlockId?,
): ValueId?! {
    const hir = lowering.file.hir;
    const id = switch (hir.exprAt(call).kind) { .Call c => c, else => return null };
    const call_node = hir.callAt(id);
    const callee = call_node.callee;
    const arguments = call_node.args;
    const analysis = &lowering.file.compiled.analysis;
    const site_idx_opt = analysis.import_site_of_call(call);
    if (site_idx_opt == null) {
        if (evaluated := tryLowerInnerModuleCall(lowering, call)) return evaluated;
        if (request := tryLowerModuleRequest(lowering, call)) return request;
        let is_module_named = false;
        if (arguments.len > 0) {
            const first_arg = hir.id_at(arguments, 0);
            if (findWhetherFileNamesLibraryModules(lowering)
                && namesLibraryModule(lowering.file, lowering.file.queries.files(), lowering.file.file, first_arg))
            {
                is_module_named = true;
            }
        }
        const has_spread = hasSpreadArgument(hir, arguments);
        if (is_module_named && !has_spread) {
            const loaded_opt = tryLowerLibraryModuleNamedToMadeRequire(allocator, lowering, call, id)?;
            if (loaded := loaded_opt) return loaded;
        }
        if (!has_spread && lowering.file.is_call_of_create_require(call)) {
            const made_opt = tryLowerCreateRequire(allocator, lowering, call, id, chain_exit)?;
            if (made := made_opt) return made;
        }
        if (!is_module_named) return null;
        return tryLowerChoiceOfBuiltinModules(allocator, lowering, call, id, chain_exit);
    }
    const site_idx = site_idx_opt.?;
    if (lowering.file.is_load_found_late(call)) return null;

    const path_to_resolve_from = analysis.path_to_resolve_from(site_idx);
    let resolved_from: FileId? = null;
    if (from_ref := path_to_resolve_from) {
        switch (from_ref) {
            .File path_atom => {
                resolved_from = lowering.file.queries.files().by_path_get(lowering.file.queries.atom_bytes(path_atom));
            },
            .PathFromOwnFolder => {},
        }
    }
    const raw_site = analysis.import_sites[site_idx];
    if (hasSpreadArgument(hir, arguments)) return null;

    const is_require_site = raw_site.is_require_kind();
    const require_call = if (is_require_site)
        lowering.file.find_require_call(callee, arguments)
    else
        null;
    const made: ExprId = if (rc := require_call) rc.require else callee;
    const modules = lowering.file.inputs.modules;
    const is_maker_replaced = mayMakerBeReplaced(lowering, made);
    const own_require = lowering.file.find_own_require(made);
    const is_own_made_kind = if (or_val := own_require)
        or_val.is_made_or_path_or_choice()
    else
        false;
    const is_direct_req = if (rc := require_call) rc.form == .Direct else true;

    const is_checked_by_identity = is_maker_replaced
        && modules.is_closed_world()
        && is_require_site
        && is_own_made_kind
        && is_direct_req;
    if (is_maker_replaced && !is_checked_by_identity && is_require_site && is_own_made_kind) {
        return null;
    }

    const is_of_other_file = if (or_val := own_require) or_val.is_of_other_file() else false;
    let exporter: FileId? = null;
    if (or_val := own_require) {
        if (path_atom := or_val.other_file_path()) {
            exporter = lowering.file.queries.files().by_path_get(lowering.file.queries.atom_bytes(path_atom));
        }
    }
    const is_way_proof = exporter != null && !mayWayFromFileBeReplaced(lowering, exporter);
    const other_values = if (is_of_other_file && !is_way_proof)
        lowering.file.other_values_any()
    else
        lowering.file.find_other_values_of_own_require(made);
    if (is_of_other_file && other_values.is_any() && exporter == null) return null;

    let test_of_value: CalleeTest = .IsTruthy;
    if (other_values.is_none()) {
        test_of_value = .IsFilled;
    } else if (other_values.is_any() && exporter != null && own_require != null) {
        const exp_file = exporter.?;
        const or_val = own_require.?;
        if (or_val.is_plain_other_file()) {
            test_of_value = CalleeTest{ IsRequireOf: exp_file };
        } else if (or_val.is_made_in_other_file()) {
            if (!modules.is_code_of_program_file(exp_file)
                || (modules.runs_tests() && !modules.requests_transitively(lowering.file.file, exp_file)))
            {
                return null;
            }
            test_of_value = CalleeTest{ IsMadeIn: exp_file };
        }
    }

    const written = lowering.file.skip_type_syntax(callee);
    const given = if (rc := require_call) rc.args else arguments;
    const answer = modules.site_answer(lowering.file.file, raw_site.kind);

    let maker_of_asked_require: FileId? = null;
    const answer_is_runtime_or_host = modules.answer_is_runtime_or_host(answer);
    if (!answer_is_runtime_or_host) {
        if (or_val := own_require) {
            if (or_val.is_made() && lowering.file.may_call_have_made_base_of_require(made)) {
                maker_of_asked_require = lowering.file.file;
            } else if (path_expr := or_val.made_for_path_expr()) {
                if (lowering.file.may_call_have_made_path(path_expr)) {
                    maker_of_asked_require = lowering.file.file;
                }
            } else if (or_val.is_made_in_other_file()) {
                maker_of_asked_require = exporter;
            }
        }
    }

    if (is_checked_by_identity) {
        if (or_val := own_require) {
            if (or_val.is_made_for_path()) {
                test_of_value = CalleeTest{ IsMadeForPathIn: lowering.file.file };
            } else {
                test_of_value = CalleeTest{ IsMadeIn: lowering.file.file };
            }
        } else {
            test_of_value = CalleeTest{ IsMadeIn: lowering.file.file };
        }
    } else if (maker_of_asked_require != null) {
        switch (test_of_value) {
            .IsFilled => test_of_value = .IsTruthy,
            else => {},
        }
    }

    const is_from_created_require = if (or_val := own_require) or_val.is_from_created_require() else false;
    const names = analysis.alternatives_of(raw_site.specifier);
    const is_type_settled = hasSettledType(hir, raw_site, names, given);
    const op_opt = findOperation(raw_site, answer, given.len, is_type_settled);
    if (op_opt == null) return null;
    const operation = op_opt.?;

    const is_left_to_loader = modules.answer_is_external(answer);
    if (path_to_resolve_from != null && path_to_resolve_from.?.is_path_from_own_folder()) {
        if (!modules.answer_is_module(answer) || is_left_to_loader) return null;
    }
    if (is_require_site && modules.answer_is_bun_test(answer)) {
        * = lowering.emit_locked_builtin(BuiltinId.BunJest);
    }

    let site_form = SiteCall.AsWritten;
    if (raw_site.is_get_builtin_module_kind()) {
        site_form = .SkipsCache;
    } else if (is_require_site && is_direct_req && isReadByTranspiler(lowering.file, callee, raw_site.specifier_node)) {
        site_form = .ReadByTranspiler;
    } else if (modules.answer_is_computed(answer) && is_direct_req) {
        let callee_read = false;
        if (is_require_site) {
            callee_read = isCalleeReadByTranspiler(lowering.file, callee);
        } else if (raw_site.is_require_resolve_kind()) {
            if (member := hir.member_key(callee)) {
                callee_read = isCalleeReadByTranspiler(lowering.file, member.object);
            }
        }
        if (callee_read && hasArmForTranspilerAlone(lowering.file, raw_site.specifier_node)) {
            site_form = .ArmReadByTranspiler;
        }
    }

    const yields_val = modules.is_site_read_as_value(lowering.file.file, call);
    const plan = createPlan(modules.stored_site(lowering.file.file, call), is_from_created_require, yields_val);
    const site = buildAnsweredSite(raw_site, answer, plan, resolved_from, site_form, maker_of_asked_require);

    const is_seen = if (p := site.plan) p.records else modules.keeps_module_object_file(lowering.file.file);
    if (is_from_created_require && is_seen) {
        const made_inner = lowering.file.skip_type_syntax(made);
        switch (hir.exprAt(made_inner).kind) {
            .Ident => lowering.created_require_of_site = lowering.make_created_require_variable(made),
            .Call => { if (is_direct_req) lowering.created_require_of_site = lowering.make_created_require_callee(); },
            else => {},
        }
    }
    if (operation == .RequireResolve && given.len > 1) return null;

    let method_expected: BuiltinId? = null;
    let method_form = RequireCallForm.Direct;
    if (rc := require_call) {
        switch (rc.form) {
            .Direct => {},
            .Call => {
                method_expected = BuiltinId.FunctionPrototypeCall;
                method_form = .Call;
            },
            .Apply => {
                method_expected = BuiltinId.FunctionPrototypeApply;
                method_form = .Apply;
            },
        }
    }

    let test_kind: CalleeTest = .IsFilled;
    if (expected := method_expected) {
        let of_receiver = ReceiverTest{ kind: .IsFilled, exporter: 0 };
        switch (test_of_value) {
            .IsMadeIn, .IsMadeForPathIn => return null,
            .IsTruthy => of_receiver = ReceiverTest{ kind: .IsTruthy, exporter: 0 },
            .IsRequireOf exp => of_receiver = ReceiverTest{ kind: .IsRequireOf, exporter: exp },
            .IsFilled, .Expected, .Method => of_receiver = ReceiverTest{ kind: .IsFilled, exporter: 0 },
        }
        if (own_require == null) return null;
        test_kind = CalleeTest{
            Method: MethodCalleeTest{
                expected: expected,
                form: method_form,
                own_require_kind: own_require.?.tag_u8(),
                of_receiver: of_receiver,
            },
        };
    } else if (lowering.file.holds_import_meta_require(callee)) {
        const may_be_another = lowering.file.bound.import_meta_may_be_modified()
            || modules.holds_replaceable_variable(lowering.file.file);
        test_kind = if (may_be_another) CalleeTest{ Expected: BuiltinId.ModuleRequire } else .IsFilled;
    } else {
        switch (classifyCallee(lowering.file, callee)) {
            .Unresolved => {
                if (lowering.file.is_require_made_for_own_file(callee)) {
                    if (!other_values.is_none() || maker_of_asked_require != null || is_checked_by_identity) {
                        return lowerTestedCall(allocator, lowering, call, chain_exit, test_of_value, operation, site)?;
                    }
                    if (!lowering.file.may_still_be_undefined(callee)) {
                        const req_val = lowering.lower_expression(callee);
                        didLowerCalleeOfSite(lowering, req_val);
                        return lowerUntestedCall(allocator, lowering, call, arguments, operation, site)?;
                    }
                    test_kind = .IsFilled;
                } else {
                    const or_callee = lowering.file.find_own_require(callee);
                    if (or_callee == null) return null;
                    switch (or_callee.?.tag_u8()) {
                        OWN_REQ_OF_FILE => test_kind = CalleeTest{ Expected: BuiltinId.ModuleRequire },
                        OWN_REQ_MADE_FOR_CHOICE => test_kind = CalleeTest{ IsMadeIn: lowering.file.file },
                        else => test_kind = test_of_value,
                    }
                }
            },
            .Bound => {
                if (lowering.file.builtins.of_pure_expr(written) == null) {
                    lowering.lower_expression_for_effect(callee);
                }
                return lowerUntestedCall(allocator, lowering, call, arguments, operation, site)?;
            },
            .Expected expected => test_kind = CalleeTest{ Expected: expected },
        }
    }
    return lowerTestedCall(allocator, lowering, call, chain_exit, test_kind, operation, site)?;
}

fn buildAnsweredSite(
    raw_site: auto,
    answer: auto,
    plan: PlannedSite?,
    resolved_from: FileId?,
    form: SiteCall,
    maker: FileId?,
): AnsweredSite {
    return AnsweredSite{
        specifier_kind: raw_site.specifier.tag_u8(),
        specifier_atom: raw_site.specifier.atom_or_zero(),
        specifier_prefix: raw_site.specifier.prefix_or_zero(),
        specifier_suffix: raw_site.specifier.suffix_or_zero(),
        specifier_node: raw_site.specifier_node,
        answer_kind: answer.tag_u8(),
        answer_module_kind: answer.module_kind_or_zero(),
        answer_module_id: answer.module_id_or_zero(),
        answer_failure: answer.failure_or_zero(),
        plan: plan,
        resolved_from: resolved_from,
        form: form,
        maker_of_asked_require: maker,
    };
}

/// Lower a `createRequire(...)` call with identity tracking and base-path validation when required.
pub fn tryLowerCreateRequire(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    id: CallId,
    chain_exit: BlockId?,
): ValueId?! {
    const hir = lowering.file.hir;
    const call_node = hir.callAt(id);
    const written = call_node.callee;
    const arguments = call_node.args;
    const own_require = lowering.file.find_own_require(call);
    const is_behind_test = lowering.file.is_create_require_behind_get_builtin_module(written);
    const modules = lowering.file.inputs.modules;
    const is_checked_by_identity = modules.is_closed_world() && mayMakerBeReplaced(lowering, call);

    let kept: VariableKey? = null;
    if (or_val := own_require) {
        if (or_val.is_made()
            && (is_checked_by_identity || modules.is_require_made_by_file_imported(lowering.file.file)))
        {
            kept = VariableKey{ RequiresMadeForOwnFile: lowering.file.file };
        } else if (or_val.is_made_for_path() && is_checked_by_identity) {
            kept = VariableKey{ RequiresMadeForPaths: lowering.file.file };
        }
    }
    const choice = lowering.file.find_chosen_require_base(call);
    const question = findQuestionOnBase(lowering, call, arguments, own_require);
    if (!is_behind_test && kept == null && choice == null && question == null) return null;

    let callee = lowering.lower_callee(written, chain_exit, null);
    if (call_node.is_chain_start()) {
        callee.function = lowering.branch_if_expression_nullish(written, callee.function, chain_exit.?);
    }
    const values = lowering.lower_arguments_values(arguments);
    let maker = callee.function;
    if (receiver := callee.receiver) {
        if (lowering.file.is_create_require_called_through_call(call)) {
            maker = emitReceiverOfRealCall(lowering, callee.function, receiver);
        }
    }
    if (is_behind_test) {
        refuseOtherCreateRequire(lowering, maker);
    }
    const made = lowering.emit_call_expression_values(call, callee, values, false);
    if (k := kept) {
        keepRequireOfRealMaker(lowering, maker, made, k);
    }
    if (place := choice) {
        keepRequireIfBaseIsOwnFile(lowering, maker, values[place], made);
    }
    if (q := question) {
        switch (q) {
            .IsInOwnFolder place => noteRequireMadeForOtherFolder(lowering, values[place], made),
            .IsPath ip => {
                const test_val = branchOnWrittenPath(allocator, lowering, ip.path, true, values[ip.place])?;
                lowering.continue_in(test_val.other);
                branchIfUrlOfPathIsAsWritten(lowering, ip.path, values[ip.place], test_val.as_written);
                noteRequire(lowering, made);
                lowering.jump(test_val.as_written);
                lowering.continue_in(test_val.as_written);
            },
        }
    }
    return made;
}

/// If `function === Function.prototype.call`, return `receiver`; otherwise return `function`.
pub fn emitReceiverOfRealCall(lowering: auto, function: ValueId, receiver: ValueId): ValueId {
    const called = lowering.builder.create_variable(null);
    lowering.builder.write_variable(called, function);
    const real = lowering.emit_builtin_itself(BuiltinId.FunctionPrototypeCall);
    const is_real = lowering.builder.strict_eq(function, real);
    const by_real = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(is_real, by_real, done);

    lowering.continue_in(by_real);
    lowering.builder.write_variable(called, receiver);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(called);
}

/// Branch to `as_written` if `path` (as string or URL object with `.href`) resolves to the same file URL as `written`.
pub fn branchIfUrlOfPathIsAsWritten(lowering: auto, written: Atom, path_val: ValueId, as_written: BlockId) {
    const bytes = lowering.file.queries.atom_bytes(written);
    const stripped = if (bytes.len > 0 && bytes[0] == '.') bytes[1..bytes.len] else bytes;
    const below = emitText(lowering, stripped);
    const given_base = path_val;

    const is_text = lowering.builder.type_test(path_val, TypeTable.STRING);
    const of_text = lowering.create_block();
    const other = lowering.create_block();
    lowering.builder.branch_blocks(is_text, of_text, other);

    lowering.continue_in(of_text);
    const replace_all = lowering.emit_builtin_itself(BuiltinId.StringPrototypeReplaceAll);
    const sep_double = emitText(lowering, "//");
    const sep_single = emitText(lowering, "/");
    const rep_args: [2]ValueId = [sep_double, sep_single];
    const norm_path = lowering.emit_call_method(replace_all, path_val, rep_args[0..2]);
    const ends_with = lowering.emit_builtin_itself(BuiltinId.StringPrototypeEndsWith);
    const ends_args: [1]ValueId = [sep_single];
    const ends_res = lowering.emit_call_method(ends_with, norm_path, ends_args[0..1]);
    const ends_as_folder = lowering.builder.to_boolean(ends_res);
    const ends_alike = lowering.create_block();
    const written_ends_slash = bytes.len > 0 && bytes[bytes.len - 1] == '/';
    if (written_ends_slash) {
        lowering.builder.branch_blocks(ends_as_folder, ends_alike, other);
    } else {
        lowering.builder.branch_blocks(ends_as_folder, other, ends_alike);
    }

    lowering.continue_in(ends_alike);
    const given_text_url = emitUrlOfPath(lowering, norm_path);
    for (directory of lowering.emit_own_directories()) {
        const parts: [2]ValueId = [directory, below];
        const expected = emitUrlOfPath(lowering, lowering.builder.strcat(parts[0..2]));
        const is_as_written = lowering.builder.strict_eq(given_text_url, expected);
        const otherwise = lowering.create_block();
        lowering.builder.branch_blocks(is_as_written, as_written, otherwise);
        lowering.continue_in(otherwise);
    }
    lowering.jump(other);

    lowering.continue_in(other);
    const is_object = lowering.builder.type_test(given_base, TypeTable.OBJECT);
    const of_object = lowering.create_block();
    const neither = lowering.create_block();
    lowering.builder.branch_blocks(is_object, of_object, neither);

    lowering.continue_in(of_object);
    const href_id = lowering.file.intern_bytes("href");
    const given_href = lowering.emit_get_text(given_base, href_id);
    for (directory of lowering.emit_own_directories()) {
        const parts: [2]ValueId = [directory, below];
        const expected = emitUrlOfPath(lowering, lowering.builder.strcat(parts[0..2]));
        const is_as_written = lowering.builder.strict_eq(given_href, expected);
        const otherwise = lowering.create_block();
        lowering.builder.branch_blocks(is_as_written, as_written, otherwise);
        lowering.continue_in(otherwise);
    }
    lowering.jump(neither);

    lowering.continue_in(neither);
}

/// Emit `Bun.pathToFileURL(path).href`.
pub fn emitUrlOfPath(lowering: auto, path_val: ValueId): ValueId {
    const convert = lowering.emit_builtin_itself(BuiltinId.BunPathToFileURL);
    const args: [1]ValueId = [path_val];
    const url = lowering.emit_call_plain(convert, args[0..1]);
    const href_id = lowering.file.intern_bytes("href");
    return lowering.emit_get_text(url, href_id);
}

/// Determine whether a `createRequire` base argument needs a runtime folder/path check.
pub fn findQuestionOnBase(lowering: auto, call: ExprId, arguments: auto, own_require: auto): QuestionOnBase? {
    if (own_require == null) return null;
    const or_val = own_require.?;
    if (or_val.is_made()) {
        if (place := lowering.file.find_base_that_a_call_made_of_own_file(call)) {
            return QuestionOnBase{ IsInOwnFolder: place };
        }
        return null;
    }
    if (given := or_val.made_for_path_expr()) {
        if (lowering.file.may_call_have_made_path(given)) {
            const path_opt = lowering.file.compiled.analysis.find_path_given_to_create_require(given);
            if (path_opt == null) return null;
            let idx: usize = 0;
            while (idx < arguments.len) : (idx += 1) {
                if (lowering.file.hir.id_at(arguments, idx) == given) {
                    return QuestionOnBase{ IsPath: QuestionIsPath{ place: idx, path: path_opt.? } };
                }
            }
        }
    }
    return null;
}

/// Throw an Error if `function` is not the real `node:module` `createRequire`.
pub fn refuseOtherCreateRequire(lowering: auto, function: ValueId) {
    const expected = lowering.emit_builtin_itself(BuiltinId.NodeModuleCreateRequire);
    const is_expected = lowering.builder.strict_eq(function, expected);
    const matched = lowering.create_block();
    const other = lowering.create_block();
    lowering.builder.branch_blocks(is_expected, matched, other);

    lowering.continue_in(other);
    const msg = emitText(
        lowering,
        "Cannot call createRequire: process.getBuiltinModule was replaced and returned a different createRequire. This executable can't load a module from a dynamic path.",
    );
    const ctor = lowering.emit_builtin_itself(BuiltinId.Error);
    const args: [1]ValueId = [msg];
    const err_obj = lowering.emit_construct_values(ctor, args[0..1], null);
    lowering.builder.throw(err_obj);

    lowering.continue_in(matched);
}

/// Record `made` in the WeakSet `kept` when `maker === createRequire`.
pub fn keepRequireOfRealMaker(lowering: auto, maker: ValueId, made: ValueId, kept: VariableKey) {
    const real = lowering.emit_builtin_itself(BuiltinId.NodeModuleCreateRequire);
    const is_real = lowering.builder.strict_eq(maker, real);
    const by_real = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(is_real, by_real, done);

    lowering.continue_in(by_real);
    addToSetOfRequires(lowering, kept, made);
    lowering.jump(done);

    lowering.continue_in(done);
}

/// Record `made` as a require for the own file if `base` equals `__filename` or `pathToFileURL(__filename).href`.
pub fn keepRequireIfBaseIsOwnFile(lowering: auto, maker: ValueId, base: ValueId, made: ValueId) {
    const for_own_file = lowering.create_block();
    const not_by_path = lowering.create_block();
    const done = lowering.create_block();
    const path_val = lowering.get_commonjs_filename();
    const is_path = lowering.builder.strict_eq(base, path_val);
    lowering.builder.branch_blocks(is_path, for_own_file, not_by_path);

    lowering.continue_in(not_by_path);
    const url = emitUrlOfPath(lowering, path_val);
    const is_url = lowering.builder.strict_eq(base, url);
    lowering.builder.branch_blocks(is_url, for_own_file, done);

    lowering.continue_in(for_own_file);
    const kept = VariableKey{ RequiresMadeForOwnFile: lowering.file.file };
    keepRequireOfRealMaker(lowering, maker, made, kept);
    lowering.jump(done);

    lowering.continue_in(done);
}

/// Note `made` in `RequiresMadeForOtherFolders` whenever `base` does not lie directly inside the file's own folder.
pub fn noteRequireMadeForOtherFolder(lowering: auto, base: ValueId, made: ValueId) {
    const starts_with = lowering.emit_builtin_itself(BuiltinId.StringPrototypeStartsWith);
    const scheme_args: [1]ValueId = [emitText(lowering, "file:")];
    const is_url = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, base, scheme_args[0..1]));
    const path_var = lowering.builder.create_variable(null);
    lowering.builder.write_variable(path_var, base);
    const of_url = lowering.create_block();
    const held = lowering.create_block();
    const in_other_folder = lowering.create_block();
    lowering.builder.branch_blocks(is_url, of_url, held);

    lowering.continue_in(of_url);
    const to_lower = lowering.emit_builtin_itself(BuiltinId.StringPrototypeToLowerCase);
    let empty_args: [0]ValueId = undefined;
    const letters = lowering.emit_call_method(to_lower, base, empty_args[0..0]);
    const no_host_args: [1]ValueId = [emitText(lowering, "file:///")];
    const has_no_host = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, letters, no_host_args[0..1]));
    let is_converted = lowering.create_block();
    const may_lack_slashes = lowering.create_block();
    lowering.builder.branch_blocks(has_no_host, is_converted, may_lack_slashes);

    lowering.continue_in(may_lack_slashes);
    const of_path_args: [1]ValueId = [emitText(lowering, "file:/")];
    const is_of_path = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, letters, of_path_args[0..1]));
    const may_have_host = lowering.create_block();
    lowering.builder.branch_blocks(is_of_path, may_have_host, in_other_folder);

    lowering.continue_in(may_have_host);
    const before_host_args: [1]ValueId = [emitText(lowering, "file://")];
    const has_host = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, letters, before_host_args[0..1]));
    lowering.builder.branch_blocks(has_host, in_other_folder, is_converted);

    const encoded_seps: [2][]const u8 = ["%2f", "%5c"];
    for (enc of encoded_seps) {
        lowering.continue_in(is_converted);
        const includes = lowering.emit_builtin_itself(BuiltinId.StringPrototypeIncludes);
        const enc_args: [1]ValueId = [emitText(lowering, enc)];
        const has_one = lowering.builder.to_boolean(lowering.emit_call_method(includes, letters, enc_args[0..1]));
        is_converted = lowering.create_block();
        lowering.builder.branch_blocks(has_one, in_other_folder, is_converted);
    }

    lowering.continue_in(is_converted);
    const convert = lowering.emit_builtin_itself(BuiltinId.BunFileURLToPath);
    const conv_args: [1]ValueId = [base];
    const converted = lowering.emit_call_plain(convert, conv_args[0..1]);
    lowering.builder.write_variable(path_var, converted);
    lowering.jump(held);

    lowering.continue_in(held);
    const path_val = lowering.builder.read_variable(path_var);
    const from_own_folder = emitPathFromOwnDirectory(lowering, path_val);
    const below_own_folder = lowering.create_block();
    const done = lowering.create_block();
    const own_args: [1]ValueId = [emitText(lowering, "./")];
    const is_below = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, from_own_folder, own_args[0..1]));
    lowering.builder.branch_blocks(is_below, below_own_folder, in_other_folder);

    lowering.continue_in(below_own_folder);
    const last_idx_of = lowering.emit_builtin_itself(BuiltinId.StringPrototypeLastIndexOf);
    const sep_args: [1]ValueId = [emitText(lowering, "/")];
    const last = lowering.emit_call_method(last_idx_of, from_own_folder, sep_args[0..1]);
    const end_of_own_folder = lowering.builder.integer(1);
    const is_in_own_folder = lowering.builder.strict_eq(last, end_of_own_folder);
    lowering.builder.branch_blocks(is_in_own_folder, done, in_other_folder);

    lowering.continue_in(in_other_folder);
    noteRequire(lowering, made);
    lowering.jump(done);

    lowering.continue_in(done);
}

/// Add `made` to `RequiresMadeForOtherFolders` if it is a function or object.
pub fn noteRequire(lowering: auto, made: ValueId) {
    const is_no_function = lowering.create_block();
    const can_be_noted = lowering.create_block();
    const done = lowering.create_block();
    const is_function = lowering.builder.type_test(made, TypeTable.FUNCTION);
    lowering.builder.branch_blocks(is_function, can_be_noted, is_no_function);

    lowering.continue_in(is_no_function);
    const is_object = lowering.builder.type_test(made, TypeTable.OBJECT);
    lowering.builder.branch_blocks(is_object, can_be_noted, done);

    lowering.continue_in(can_be_noted);
    const noted = VariableKey{ RequiresMadeForOtherFolders: lowering.file.file };
    addToSetOfRequires(lowering, noted, made);
    lowering.jump(done);

    lowering.continue_in(done);
}

/// Lazily initialize module WeakSet `set` and insert `made`.
pub fn addToSetOfRequires(lowering: auto, set: VariableKey, made: ValueId) {
    const variable = lowering.file.ensure_variable(set);
    const held = lowering.builder.get_module_variable(variable);
    const requires = lowering.builder.create_variable(null);
    lowering.builder.write_variable(requires, held);
    const adding = lowering.create_block();
    const split = lowering.split_on_type(held, TypeTable.ABSENT);
    lowering.builder.switch_to(split.not_taken);
    lowering.jump(adding);

    lowering.builder.switch_to(split.taken);
    const ctor = lowering.emit_builtin_itself(BuiltinId.WeakSet);
    let empty: [0]ValueId = undefined;
    const first = lowering.emit_construct_values(ctor, empty[0..0], null);
    lowering.builder.put_module_variable(variable, first);
    lowering.builder.write_variable(requires, first);
    lowering.jump(adding);

    lowering.continue_in(adding);
    const req_set = lowering.builder.read_variable(requires);
    const add_fn = lowering.emit_builtin_itself(BuiltinId.WeakSetPrototypeAdd);
    const add_args: [1]ValueId = [made];
    * = lowering.emit_call_method(add_fn, req_set, add_args[0..1]);
}

/// Test whether `made` is a member of the lazily initialized WeakSet `set`.
pub fn emitTestOfSetOfRequires(lowering: auto, set: VariableKey, made: ValueId): ValueId {
    const variable = lowering.file.ensure_variable(set);
    const is_held = lowering.builder.create_variable(null);
    const decided = lowering.create_block();
    const held = lowering.builder.get_module_variable(variable);
    const split = lowering.split_on_type(held, TypeTable.ABSENT);
    lowering.builder.switch_to(split.taken);
    lowering.builder.write_variable(is_held, lowering.builder.boolean(false));
    lowering.jump(decided);

    lowering.builder.switch_to(split.not_taken);
    const has_fn = lowering.emit_builtin_itself(BuiltinId.WeakSetPrototypeHas);
    const has_args: [1]ValueId = [made];
    const has_req = lowering.builder.to_boolean(lowering.emit_call_method(has_fn, held, has_args[0..1]));
    lowering.builder.write_variable(is_held, has_req);
    lowering.jump(decided);

    lowering.continue_in(decided);
    return lowering.builder.read_variable(is_held);
}

/// True when tests may mock `node:module` or replace variables in this file.
pub fn mayTestsReplaceWhatWasMade(lowering: auto): bool {
    const modules = lowering.file.inputs.modules;
    return modules.runs_tests()
        && (modules.may_be_mocked_runtime(RuntimeModule.NodeModule)
            || modules.holds_replaceable_variable(lowering.file.file));
}

/// True when `createRequire` or `Function.prototype.call` may have been replaced.
pub fn mayMakerBeReplaced(lowering: auto, made: ExprId): bool {
    if (mayTestsReplaceWhatWasMade(lowering)) return true;
    if (lowering.file.is_builtin_replaced(BuiltinId.FunctionPrototypeCall)) return true;
    return lowering.file.is_builtin_replaced(BuiltinId.NodeModuleCreateRequire)
        && !isMadeByImportedName(lowering.file.hir, lowering.file.bound, made);
}

/// True when a loader alias may be replaced at runtime.
pub fn mayLoaderBeReplaced(lowering: auto, alias: auto): bool {
    if (a := alias) {
        if (a.is_import()) return mayWayFromFileBeReplaced(lowering, null);
    }
    return mayTestsReplaceWhatWasMade(lowering);
}

/// True when a module-to-module import path may be mocked or replaced.
pub fn mayWayFromFileBeReplaced(lowering: auto, exporter: FileId?): bool {
    const modules = lowering.file.inputs.modules;
    if (modules.runs_tests() || modules.reaches_mock(lowering.file.file)) return true;
    if (from_file := exporter) {
        if (modules.may_be_mocked_file(from_file) || modules.holds_replaceable_variable(from_file)) return true;
    }
    return lowering.file.imports_replaceable_variable();
}

/// Emit a runtime test on `value` for `IsTruthy` or `IsRequireOf`.
pub fn emitTestOfValue(lowering: auto, value: ValueId, test_kind: CalleeTest): ValueId? {
    switch (test_kind) {
        .IsTruthy => return lowering.builder.to_boolean(value),
        .IsRequireOf file_id => {
            const mod_id = lowering.file.fragment.declare_module_file(file_id);
            const expected = lowering.builder.module_builtin(BuiltinId.ModuleRequire, mod_id);
            return lowering.builder.strict_eq(value, expected);
        },
        else => return null,
    }
}

/// Lower a call to a made `require` or loader alias passing a single known library module name.
pub fn tryLowerLibraryModuleNamedToMadeRequire(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    id: CallId,
): ValueId?! {
    const hir = lowering.file.hir;
    const call_node = hir.callAt(id);
    const arguments = call_node.args;
    if (!call_node.is_chain_no() || arguments.len != 1) return null;
    const argument = hir.id_at(arguments, 0);
    const files = lowering.file.queries.files();
    lowering.file.resolve_loads_through_imported_loaders(files, lowering.file.file);
    const named = lowering.file.named_modules_for_expr(files, lowering.file.file, argument);
    if (named.len == 0) return null;

    const is_made = lowering.file.is_made_require(call_node.callee);
    const alias = lowering.file.resolve_loader_alias(call_node.callee);
    if ((!is_made && alias == null) || mayLoaderBeReplaced(lowering, alias)) return null;

    const written = lowering.file.skip_type_syntax(argument);
    const name_opt = findConstantText(lowering.file, written);
    if (name_opt == null) return null;
    const name = name_opt.?;
    if (isNameForTranspilerAlone(lowering.file, name)) return null;

    let found_mod: u32? = null;
    for (entry of named) {
        if (entry.name == name) {
            found_mod = entry.module_id;
            break;
        }
    }
    if (found_mod == null) return null;
    const site = AnsweredSite{
        specifier_kind: SPECIFIER_CONSTANT,
        specifier_atom: name,
        specifier_prefix: 0,
        specifier_suffix: 0,
        specifier_node: argument,
        answer_kind: ANSWER_MODULE,
        answer_module_kind: 1,
        answer_module_id: found_mod.?,
        answer_failure: ModuleFailureId.fromRaw(0),
        plan: null,
        resolved_from: null,
        form: .AsWritten,
        maker_of_asked_require: null,
    };
    if (!is_made || lowering.file.may_still_be_undefined(call_node.callee)) {
        return lowerTestedCall(allocator, lowering, call, null, .IsFilled, .Require, site)?;
    }
    * = lowering.lower_expression(call_node.callee);
    return lowerUntestedCall(allocator, lowering, call, arguments, .Require, site)?;
}

/// Lower a call selecting among a finite conditional set of builtin library modules.
pub fn tryLowerChoiceOfBuiltinModules(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    id: CallId,
    chain_exit: BlockId?,
): ValueId?! {
    const hir = lowering.file.hir;
    const call_node = hir.callAt(id);
    if (call_node.args.len == 0) return null;
    const argument = hir.id_at(call_node.args, 0);
    const files = lowering.file.queries.files();
    lowering.file.resolve_loads_through_imported_loaders(files, lowering.file.file);
    const named = lowering.file.named_modules_for_expr(files, lowering.file.file, argument);

    let spelled = SpelledModuleList.init(allocator);
    defer spelled.~init();
    for (entry of named) {
        if (!isNameForTranspilerAlone(lowering.file, entry.name)) {
            spelled.items.append(SpelledModule{
                spelling: entry.name,
                module_kind: 1,
                module_id: entry.module_id,
                is_left_to_loader: false,
            })?;
        }
    }
    if (hasSpreadArgument(hir, call_node.args) || lowering.file.find_resolved_form(argument) != null) {
        return null;
    }
    const every_opt = findModulesOfEveryValue(allocator, lowering.file, argument, spelled.items.items)?;
    if (every_opt == null) return null;
    let every = move every_opt.?;
    defer every.~init();

    let test_kind: CalleeTest = .IsFilled;
    switch (classifyCallee(lowering.file, call_node.callee)) {
        .Expected expected => test_kind = CalleeTest{ Expected: expected },
        .Unresolved => {
            const alias = lowering.file.resolve_loader_alias(call_node.callee);
            if (alias == null || mayLoaderBeReplaced(lowering, alias)) return null;
            test_kind = .IsFilled;
        },
        .Bound => return null,
    }
    const site = AnsweredSite{
        specifier_kind: SPECIFIER_UNKNOWN,
        specifier_atom: 0,
        specifier_prefix: 0,
        specifier_suffix: 0,
        specifier_node: argument,
        answer_kind: ANSWER_COMPUTED,
        answer_module_kind: 0,
        answer_module_id: 0,
        answer_failure: ModuleFailureId.fromRaw(0),
        plan: null,
        resolved_from: null,
        form: .SkipsCache,
        maker_of_asked_require: null,
    };
    lowering.set_computed_candidates(spelled.items.items);
    return lowerTestedCall(allocator, lowering, call, chain_exit, test_kind, .Require, site)?;
}

/// Lower TypeScript `import x = require("...")`.
pub fn lowerImportEqualsRequire(
    allocator: std.mem.Allocator,
    lowering: auto,
    declaration: ImportEqualsId,
): ValueId?! {
    const analysis = &lowering.file.compiled.analysis;
    const site_idx_opt = analysis.import_site_index_import_equals(declaration);
    if (site_idx_opt == null) return null;
    const raw_site = analysis.import_sites[site_idx_opt.?];
    const modules = lowering.file.inputs.modules;
    const own_file = lowering.file.file;
    const name = lowering.file.bound.declared_symbol_import_equals(declaration);
    const answer = modules.site_answer_import_equals(own_file, declaration);
    const yields_val = modules.holder(own_file, name) == null;
    const plan = createPlan(modules.site_at_import_equals(own_file, declaration), false, yields_val);
    const site = buildAnsweredSite(raw_site, answer, plan, null, .ReadByTranspiler, null);
    let written: ValueId? = null;
    if (site.answer_kind == ANSWER_COMPUTED && site.specifier_kind == SPECIFIER_CONSTANT) {
        written = emitNameAsGiven(lowering, site.specifier_atom, null);
    }
    return emitRequire(allocator, lowering, site, written)?;
}

/// Emit the expected builtin value for `expected` (handling module-scoped vs realm-scoped builtins).
pub fn emitExpectedCallee(lowering: auto, expected: BuiltinId): ValueId {
    if (expected == BuiltinId.ModuleRequire) {
        if (req := lowering.find_require_of_run()) return req;
    }
    switch (lowering.file.builtin_scope(expected)) {
        .Module => return lowering.builder.module_builtin(expected, lowering.file.module_id()),
        .Realm => return lowering.builder.builtin(expected, true),
    }
}

/// Test whether `callee` is the current file's `require` (or one made for this file across runs).
pub fn emitTestOfOwnRequire(lowering: auto, callee: ValueId): ValueId {
    const expected = emitExpectedCallee(lowering, BuiltinId.ModuleRequire);
    const is_expected = lowering.builder.strict_eq(callee, expected);
    if (!lowering.file.keeps_requires_of_runs()) return is_expected;

    const is_own = lowering.builder.create_variable(null);
    const of_this_run = lowering.create_block();
    const of_other_run = lowering.create_block();
    const decided = lowering.create_block();
    lowering.builder.branch_blocks(is_expected, of_this_run, of_other_run);

    lowering.continue_in(of_this_run);
    lowering.builder.write_variable(is_own, lowering.builder.boolean(true));
    lowering.jump(decided);

    lowering.continue_in(of_other_run);
    const kept = VariableKey{ RequiresMadeForOwnFile: lowering.file.file };
    const is_kept = emitTestOfSetOfRequires(lowering, kept, callee);
    lowering.builder.write_variable(is_own, is_kept);
    lowering.jump(decided);

    lowering.continue_in(decided);
    return lowering.builder.read_variable(is_own);
}

/// Test a `.call` / `.apply` invocation on a require receiver.
pub fn emitTestOfMethod(
    lowering: auto,
    callee: auto,
    expected: BuiltinId,
    own_require_kind: u8,
    of_receiver: CalleeTest,
): ValueId {
    const receiver = callee.receiver.?;
    const is_followed = lowering.builder.create_variable(null);
    const method_is_expected = lowering.create_block();
    const method_is_other = lowering.create_block();
    const decided = lowering.create_block();
    const expected_method = emitExpectedCallee(lowering, expected);
    const is_method = lowering.builder.strict_eq(callee.function, expected_method);
    lowering.builder.branch_blocks(is_method, method_is_expected, method_is_other);

    lowering.continue_in(method_is_expected);
    let is_require = lowering.builder.boolean(true);
    switch (own_require_kind) {
        OWN_REQ_OF_FILE => is_require = emitTestOfOwnRequire(lowering, receiver),
        OWN_REQ_MADE_FOR_CHOICE => {
            const kept = VariableKey{ RequiresMadeForOwnFile: lowering.file.file };
            is_require = emitTestOfSetOfRequires(lowering, kept, receiver);
        },
        else => {
            if (tested := emitTestOfValue(lowering, receiver, of_receiver)) {
                is_require = tested;
            }
        },
    }
    lowering.builder.write_variable(is_followed, is_require);
    lowering.jump(decided);

    lowering.continue_in(method_is_other);
    lowering.builder.write_variable(is_followed, lowering.builder.boolean(false));
    lowering.jump(decided);

    lowering.continue_in(decided);
    return lowering.builder.read_variable(is_followed);
}

/// Dispatch the lowered module operation (`Require`, `RequireResolve`, or `ImportMetaResolve`) after path-check guards.
pub fn emitOperation(
    allocator: std.mem.Allocator,
    lowering: auto,
    operation: ModuleOperation,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    if (text := specifier) {
        const test_opt = branchOnPathMadeByCall(allocator, lowering, site, site.specifier_node, text)?;
        if (test_val := test_opt) {
            lowering.continue_in(test_val.other);
            const err_val = emitRefusalOfOtherPath(lowering, test_val.written, "MODULE_NOT_FOUND");
            lowering.builder.throw(err_val);
            lowering.continue_in(test_val.as_written);
        }
    }
    switch (operation) {
        .Require => return emitRequire(allocator, lowering, site, specifier),
        .RequireResolve => return emitRequireResolve(allocator, lowering, site, specifier),
        .ImportMetaResolve => {
            if (site.answer_kind == ANSWER_MODULE) {
                const mod_ref = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
                return emitResolveModule(lowering, site, null, mod_ref, .Url);
            }
            if (site.answer_kind == ANSWER_COMPUTED) {
                return emitImportMetaResolveOfComputedName(allocator, lowering, site, specifier);
            }
            unreachable;
        },
    }
}

/// Emit `import.meta.resolve(specifier)` when the specifier is computed among candidate modules.
pub fn emitImportMetaResolveOfComputedName(
    allocator: std.mem.Allocator,
    lowering: auto,
    site: AnsweredSite,
    specifier_opt: ValueId?,
): ValueId! {
    const specifier = specifier_opt ?? lowering.builder.@"undefined"();
    const referrer = referrerOf(lowering, site);
    const spelled_modules = lowering.get_computed_candidates();

    let answered = SpelledModuleList.init(allocator);
    defer answered.~init();
    for (spelled of spelled_modules) {
        const mod_ref = lowering.make_module_ref(spelled.module_kind, spelled.module_id);
        if (!lowering.is_external_or_runtime(mod_ref)
            && lowering.file.does_import_meta_resolve_ask_resolver(lowering.file.queries.atom_bytes(spelled.spelling)))
        {
            answered.items.append(spelled)?;
        }
    }
    if (answered.items.items.len == 0) {
        return emitResolveDynamic(lowering, specifier, referrer, .Url);
    }

    const result = lowering.builder.create_variable(null);
    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    let arms = std.array_list.Managed(BlockId).init(allocator);
    defer arms.deinit();
    strings.ensureTotalCapacity(answered.items.items.len)?;
    arms.ensureTotalCapacity(answered.items.items.len)?;
    for (spelled of answered.items.items) {
        strings.append(lowering.file.intern_atom(spelled.spelling))?;
        arms.append(lowering.create_block())?;
    }
    const otherwise = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.switch_string_blocks(specifier, strings.items, arms.items, otherwise);

    let idx: usize = 0;
    while (idx < answered.items.items.len) : (idx += 1) {
        const spelled = answered.items.items[idx];
        lowering.continue_in(arms.items[idx]);
        const mod_ref = lowering.make_module_ref(spelled.module_kind, spelled.module_id);
        const found = emitResolveOfName(lowering, spelled.spelling, null, mod_ref, .Url);
        lowering.builder.write_variable(result, found);
        lowering.jump(done);
    }
    lowering.continue_in(otherwise);
    const fallback = emitResolveDynamic(lowering, specifier, referrer, .Url);
    lowering.builder.write_variable(result, fallback);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// Attach expected exports layout type information to a required module value.
pub fn expectExportsLayout(lowering: auto, module: auto, required: ValueId): ValueId {
    if (file_id := lowering.module_ref_file(module)) {
        if (expected := lowering.find_exports_type(file_id)) {
            return lowering.expect_type(required, expected);
        }
    }
    return required;
}

/// Lower an inner module call if it has a pre-computed `PlannedSite`.
pub fn tryLowerInnerModuleCall(lowering: auto, call: ExprId): ValueId? {
    const modules = lowering.file.inputs.modules;
    const file_id = lowering.file.file;
    const yields_val = modules.is_site_read_as_value(file_id, call);
    const plan_opt = createPlan(modules.stored_site(file_id, call), false, yields_val);
    if (plan_opt == null) return null;
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return emitPlannedRequire(lowering, plan_opt.?);
}

/// Lower `require.bind(require, id)` into a closure for the requested module.
pub fn tryLowerModuleRequest(lowering: auto, call: ExprId): ValueId? {
    const modules = lowering.file.inputs.modules;
    const file_id = lowering.file.file;
    if (modules.requested_module(file_id, call) == null) return null;
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const request = lowering.file.declare_module_request(call);
    return lowering.emit_closure(request, null);
}

/// Emit the body of a `require.bind(require, id)` request thunk.
pub fn emitRequestedModule(lowering: auto, call: ExprId): ValueId {
    const modules = lowering.file.inputs.modules;
    const file_id = lowering.file.file;
    const plan_opt = createPlan(modules.requested_module(file_id, call), false, true);
    if (plan := plan_opt) return emitPlannedRequire(lowering, plan);
    std.debug.assert(false);
    return lowering.builder.@"undefined"();
}

/// Emit module evaluation and optional `require` recording for a `PlannedSite`.
pub fn emitPlannedRequire(lowering: auto, plan: PlannedSite): ValueId {
    const target = lowering.make_module_ref(plan.target_kind, plan.target_id);
    const mod_id = lowering.file.fragment.declare_module(target);
    const referrer = lowering.current_module_id();
    const requirer_object: ValueId? = if (plan.records) lowering.find_requirer_object() else null;
    const requirer = if (plan.records)
        lowering.file.fragment.declare_module_file(lowering.file.file)
    else
        referrer;
    if (plan.records) {
        lowering.builder.record_require(mod_id, requirer, requirer_object, plan.is_from_created_require, false);
    }
    const is_bare = plan.is_bare && lowering.is_module_body() && lowering.handler() == null;
    const is_call_of_require = lowering.is_file_or_runtime(target);
    lowering.builder.evaluate_module(mod_id, referrer, is_bare, is_call_of_require);
    if (plan.records) {
        const names_run = requirer_object != null;
        lowering.builder.record_require(mod_id, requirer, requirer_object, plan.is_from_created_require, names_run);
    }
    if (!plan.yields_value) return lowering.builder.boolean(true);
    if (required := lowering.emit_commonjs_module_value(target)) {
        return expectExportsLayout(lowering, target, required);
    }
    std.debug.assert(false);
    return lowering.builder.boolean(true);
}

/// Look up the CommonJS module required for an automatic JSX runtime import.
pub fn findRequiredJsxModule(lowering: auto, jsx_import: auto): ModuleRefHandle? {
    const modules = lowering.file.inputs.modules;
    const file_id = lowering.file.file;
    if (modules.kind(file_id) != .CommonJs) return null;
    const found = modules.find_site_answer_module(file_id, jsx_import.site_kind());
    if (found == null) return null;
    const m = found.?;
    return ModuleRefHandle{
        kind: lowering.module_ref_kind(m),
        id: lowering.module_ref_id(m),
    };
}

/// Emit a `require` of the JSX runtime module if its specifier is constant.
pub fn emitRequireOfJsxModule(allocator: std.mem.Allocator, lowering: auto, jsx_import: auto): ValueId?! {
    const handle_opt = findRequiredJsxModule(lowering, jsx_import);
    if (handle_opt == null) return null;
    const handle = handle_opt.?;
    const analysis = &lowering.file.compiled.analysis;
    const site_idx_opt = analysis.import_site_index(jsx_import.site_kind());
    if (site_idx_opt == null) return null;
    const spec_atom = analysis.constant_specifier_of(site_idx_opt.?);
    if (spec_atom == null) return null;
    const spec_id = lowering.file.intern_atom(spec_atom.?);
    const mod_ref = lowering.make_module_ref(handle.kind, handle.id);
    return emitRequireOfCandidate(allocator, lowering, mod_ref, spec_id)?;
}

/// Emit property read on the required JSX runtime module when it uses CommonJS interop.
pub fn emitRequiredJsxImport(allocator: std.mem.Allocator, lowering: auto, jsx_import: auto, name: StringId): ValueId?! {
    const handle_opt = findRequiredJsxModule(lowering, jsx_import);
    if (handle_opt == null) return null;
    const mod_ref = lowering.make_module_ref(handle_opt.?.kind, handle_opt.?.id);
    if (lowering.file.inputs.modules.interop(mod_ref).kind != .CommonJs) return null;
    const exports_opt = emitRequireOfJsxModule(allocator, lowering, jsx_import)?;
    if (exports_opt == null) return null;
    return lowering.emit_get_text(exports_opt.?, name);
}

/// Emit all deduplicated JSX runtime module loads for the current file.
pub fn emitLoadsOfJsxModules(allocator: std.mem.Allocator, lowering: auto)! {
    const imports = lowering.file.inputs.modules.jsx_bindings(lowering.file.file);
    let seen = std.array_list.Managed(u64).init(allocator);
    defer seen.deinit();
    for (entry of imports) {
        const site_key = entry.jsx_import.site_kind_key();
        let already = false;
        for (k of seen.items) { if (k == site_key) { already = true; break; } }
        if (!already) {
            seen.append(site_key)?;
            const modules = lowering.file.inputs.modules;
            if (failure := modules.find_site_answer_failure(lowering.file.file, entry.jsx_import.site_kind())) {
                * = emitModuleFailure(lowering, failure, ModuleRequestKind.Require);
            } else {
                * = emitRequireOfJsxModule(allocator, lowering, entry.jsx_import)?;
            }
        }
    }
}

/// Emit `require_module`, checking any alternate cached forms first if present.
pub fn emitRequireModule(allocator: std.mem.Allocator, lowering: auto, module: auto, specifier: StringId): ValueId! {
    const id = lowering.file.fragment.declare_module(module);
    const referrer = lowering.file.module_id();
    const requirer_object = lowering.find_requirer_object();
    const modules = lowering.file.inputs.modules;

    let forms = std.array_list.Managed(FileId).init(allocator);
    defer forms.deinit();
    for (pair of modules.forms_require_checks_first(module)) {
        if (!modules.is_left_out_file(pair.form)) {
            forms.append(pair.form)?;
        }
    }
    if (forms.items.len == 0) {
        const required = lowering.builder.require_module(id, referrer, specifier, requirer_object, false);
        return expectExportsLayout(lowering, module, required);
    }

    const answer = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    for (form_file of forms.items) {
        const form_id = lowering.file.fragment.declare_module_file(form_file);
        const held = lowering.builder.require_module(form_id, referrer, specifier, null, true);
        const is_not_held = lowering.builder.type_test(held, TypeTable.UNDEFINED);
        lowering.builder.write_variable(answer, held);
        const not_held = lowering.create_block();
        lowering.builder.branch_blocks(is_not_held, not_held, done);
        lowering.continue_in(not_held);
    }
    const required = lowering.builder.require_module(id, referrer, specifier, requirer_object, false);
    lowering.builder.write_variable(answer, required);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(answer);
}

/// True when requiring `module` may need to re-enter the loader (eviction, mocks, cache access, or non-node builtins).
pub fn mayLoadAgain(lowering: auto, module: auto): bool {
    const modules = lowering.file.inputs.modules;
    if (of_library := lowering.module_ref_runtime(module)) {
        return modules.is_code_of_program(lowering.current_module())
            && !lowering.file.has_name_without_node_prefix(of_library)
            && of_library != RuntimeModule.Bun
            && of_library != RuntimeModule.BunTest;
    }
    const file_opt = lowering.module_ref_file(module);
    if (file_opt == null) return false;
    if (!modules.is_code_of_program(module)) return false;
    switch (modules.kind(file_opt.?)) {
        .SourceText => {
            return modules.may_be_evicted(module)
                || modules.may_be_mocked(module)
                || modules.reaches_entries_of_cache();
        },
        .CommonJs => {
            return modules.may_be_evicted(module)
                || (modules.may_be_mocked(module) && lowering.file.lies_in_package());
        },
        else => return false,
    }
}

/// Require a single candidate module, using a planned require when already evaluated and non-reloadable.
pub fn emitRequireOfCandidate(allocator: std.mem.Allocator, lowering: auto, module: auto, specifier: StringId): ValueId! {
    const referrer = lowering.current_module();
    let is_evaluated = false;
    for (req of lowering.file.inputs.modules.requests_of(referrer)) {
        if (req.kind == ModuleRequestKind.Require && req.target_eql(module)) {
            is_evaluated = true;
            break;
        }
    }
    if (!is_evaluated || mayLoadAgain(lowering, module)) {
        return emitRequireModule(allocator, lowering, module, specifier);
    }
    return emitPlannedRequire(lowering, PlannedSite{
        target_kind: lowering.module_ref_kind(module),
        target_id: lowering.module_ref_id(module),
        is_bare: false,
        records: true,
        is_from_created_require: false,
        yields_value: true,
    });
}

/// Emit `require` for `site`, branching on stored loader hooks when active.
pub fn emitRequire(
    allocator: std.mem.Allocator,
    lowering: auto,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    if (site.answer_kind != ANSWER_MODULE || site.specifier_kind != SPECIFIER_CONSTANT) {
        return emitRequireThatBuildAnswers(allocator, lowering, site, specifier);
    }
    const module = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
    const is_bun_builtin = lowering.is_bun_or_bun_test(module);
    const is_call_of_require = site.form != .SkipsCache && !is_bun_builtin;
    if (!is_call_of_require || !asksLoaderFunctions(lowering)) {
        return emitRequireThatBuildAnswers(allocator, lowering, site, specifier);
    }
    const referrer = referrerOf(lowering, site);
    const are_stored = lowering.builder.are_loader_functions_stored();
    const answer_var = lowering.builder.create_variable(null);
    const first_blk = lowering.create_block();
    const second_blk = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(are_stored, first_blk, second_blk);
    const prev_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = false;

    lowering.continue_in(first_blk);
    const loader_name = emitNameForLoaderFunctions(lowering, module, site.specifier_atom, specifier);
    const first_res = emitRequireByName(lowering, loader_name, referrer);
    lowering.builder.write_variable(answer_var, first_res);
    lowering.jump(done);

    lowering.continue_in(second_blk);
    const second_res = emitRequireThatBuildAnswers(allocator, lowering, site.inOneArm(true), specifier)?;
    lowering.builder.write_variable(answer_var, second_res);
    lowering.jump(done);

    lowering.is_call_in_tail_position = prev_tail;
    lowering.continue_in(done);
    return lowering.builder.read_variable(answer_var);
}

/// Emit dynamic `require(name)` with the current requirer object.
pub fn emitRequireByName(lowering: auto, name: ValueId, referrer: ModuleId): ValueId {
    const requirer_object = lowering.find_requirer_object();
    return lowering.builder.require_dynamic(name, referrer, requirer_object, false, false);
}

/// True when loader hooks (`Module._resolveFilename`, `Module._extensions`, etc.) must be consulted.
pub fn asksLoaderFunctions(lowering: auto): bool {
    const modules = lowering.file.inputs.modules;
    return modules.asks_loader_functions() && modules.is_code_of_program(lowering.current_module());
}

/// Emit the module name passed to custom loader functions, adding `node:` prefix if loaded asynchronously.
pub fn emitNameForLoaderFunctions(
    lowering: auto,
    module: auto,
    written: Atom,
    given: ValueId?,
): ValueId {
    if (!lowering.is_runtime_module(module)) {
        return emitNameAsGiven(lowering, written, given);
    }
    const read_opt = builtinNamed(lowering.file, written, module);
    if (read_opt == null) return emitNameAsGiven(lowering, written, given);
    const read = read_opt.?;
    const written_bytes = lowering.file.queries.atom_bytes(written);
    const is_as_written = std.mem.eql(u8, read.name, written_bytes);
    const has_node_prefix = std.mem.startsWith(u8, read.name, "node:");
    const gets_prefix = is_as_written
        && read.is_node_builtin
        && !has_node_prefix
        && lowering.file.inputs.modules.tracks_first_load(lowering.file.file);
    if (!gets_prefix) return emitText(lowering, read.name);

    const file_mod = lowering.file.module_id();
    const reads_as_written = lowering.builder.was_loaded_synchronously(file_mod);
    const answer_var = lowering.builder.create_variable(null);
    const first_blk = lowering.create_block();
    const second_blk = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(reads_as_written, first_blk, second_blk);
    const prev_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = false;

    lowering.continue_in(first_blk);
    lowering.builder.write_variable(answer_var, emitText(lowering, read.name));
    lowering.jump(done);

    lowering.continue_in(second_blk);
    lowering.builder.write_variable(answer_var, emitText(lowering, read.alias_path));
    lowering.jump(done);

    lowering.is_call_in_tail_position = prev_tail;
    lowering.continue_in(done);
    return lowering.builder.read_variable(answer_var);
}

/// Emit `require` answered by the build, accounting for whole-path loaders, `process.getBuiltinModule`, and `require.cache`.
pub fn emitRequireThatBuildAnswers(
    allocator: std.mem.Allocator,
    lowering: auto,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    if (whole_path := specifier) {
        const raw_ans = lowering.reconstruct_answer(site);
        if (isWholePathForLoader(lowering.file, raw_ans, site.specifier_node)) {
            return emitRequireByName(lowering, whole_path, referrerOf(lowering, site));
        }
    }
    if (site.form == .SkipsCache && site.answer_kind == ANSWER_MODULE && site.specifier_kind == SPECIFIER_CONSTANT) {
        const mod_ref = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
        if (found := tryEmitCallOfGetBuiltinModule(lowering, mod_ref, site.specifier_atom)) {
            return found;
        }
    }
    if (site.form != .SkipsCache && site.answer_kind == ANSWER_MODULE && site.specifier_kind == SPECIFIER_CONSTANT) {
        const mod_ref = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
        if (cached_name := tryEmitNameThatEntryInCacheMayAnswer(lowering, mod_ref, site.specifier_atom)) {
            const referrer = referrerOf(lowering, site);
            if (site.form != .ReadByTranspiler) {
                return emitRequireByName(lowering, cached_name.text, referrer);
            }
            return emitRequireBesideEntryInCacheForSite(allocator, lowering, cached_name, referrer, site.inOneArm(true), specifier);
        }
    }
    return emitRequireOfAnswer(allocator, lowering, site, specifier);
}

/// If a `require.cache` entry may intercept `written`, return its lookup text and builtin classification.
pub fn tryEmitNameThatEntryInCacheMayAnswer(
    lowering: auto,
    module: auto,
    written: Atom,
): NameLookedUpInCache? {
    const modules = lowering.file.inputs.modules;
    if (!modules.is_code_of_program(lowering.current_module())) return null;
    const read_opt = builtinNamed(lowering.file, written, module);
    if (read_opt == null) return null;
    const read = read_opt.?;
    if (!modules.may_entry_in_cache_stand_under(read.name)) return null;
    let nb: NodeBuiltin? = null;
    if (read.is_node_builtin) {
        if (lowering.is_external_module(module)) {
            nb = NodeBuiltin{ LeftToHost: read.alias_path };
        } else {
            nb = .InProgram;
        }
    }
    return NameLookedUpInCache{
        text: emitText(lowering, read.name),
        node_builtin: nb,
    };
}

/// Branch between `require.cache` lookup (sync load) and prefixed/program require (async load) for an `AnsweredSite`.
pub fn emitRequireBesideEntryInCacheForSite(
    allocator: std.mem.Allocator,
    lowering: auto,
    name: NameLookedUpInCache,
    referrer: ModuleId,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    const modules = lowering.file.inputs.modules;
    if (!modules.tracks_first_load(lowering.file.file) || name.node_builtin == null) {
        return emitRequireByName(lowering, name.text, referrer);
    }
    const nb = name.node_builtin.?;
    const reads_as_written = lowering.builder.was_loaded_synchronously(lowering.file.module_id());
    const answer_var = lowering.builder.create_variable(null);
    const first_blk = lowering.create_block();
    const second_blk = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(reads_as_written, first_blk, second_blk);
    const prev_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = false;

    lowering.continue_in(first_blk);
    lowering.builder.write_variable(answer_var, emitRequireByName(lowering, name.text, referrer));
    lowering.jump(done);

    lowering.continue_in(second_blk);
    let second_res = lowering.builder.@"undefined"();
    switch (nb) {
        .LeftToHost with_prefix => {
            second_res = emitRequireByName(lowering, emitText(lowering, with_prefix), referrer);
        },
        .InProgram => {
            second_res = emitRequireOfAnswer(allocator, lowering, site, specifier)?;
        },
    }
    lowering.builder.write_variable(answer_var, second_res);
    lowering.jump(done);

    lowering.is_call_in_tail_position = prev_tail;
    lowering.continue_in(done);
    return lowering.builder.read_variable(answer_var);
}

/// Branch between `require.cache` lookup and candidate require for a `SpelledModule`.
pub fn emitRequireBesideEntryInCacheForCandidate(
    allocator: std.mem.Allocator,
    lowering: auto,
    name: NameLookedUpInCache,
    referrer: ModuleId,
    module: auto,
    written: Atom,
): ValueId! {
    const modules = lowering.file.inputs.modules;
    if (!modules.tracks_first_load(lowering.file.file) || name.node_builtin == null) {
        return emitRequireByName(lowering, name.text, referrer);
    }
    const nb = name.node_builtin.?;
    const reads_as_written = lowering.builder.was_loaded_synchronously(lowering.file.module_id());
    const answer_var = lowering.builder.create_variable(null);
    const first_blk = lowering.create_block();
    const second_blk = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(reads_as_written, first_blk, second_blk);
    const prev_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = false;

    lowering.continue_in(first_blk);
    lowering.builder.write_variable(answer_var, emitRequireByName(lowering, name.text, referrer));
    lowering.jump(done);

    lowering.continue_in(second_blk);
    let second_res = lowering.builder.@"undefined"();
    switch (nb) {
        .LeftToHost with_prefix => {
            second_res = emitRequireByName(lowering, emitText(lowering, with_prefix), referrer);
        },
        .InProgram => {
            const spelling = lowering.file.intern_atom(written);
            second_res = emitRequireOfCandidate(allocator, lowering, module, spelling)?;
        },
    }
    lowering.builder.write_variable(answer_var, second_res);
    lowering.jump(done);

    lowering.is_call_in_tail_position = prev_tail;
    lowering.continue_in(done);
    return lowering.builder.read_variable(answer_var);
}

/// Record whether the current file was first loaded synchronously.
pub fn noteFirstLoad(lowering: auto) {
    if (lowering.file.inputs.modules.tracks_first_load(lowering.file.file)) {
        * = lowering.builder.was_loaded_synchronously(lowering.file.module_id());
    }
}

/// Emit `process.getBuiltinModule(name)` for mocked or non-Node builtins when skipping cache.
pub fn tryEmitCallOfGetBuiltinModule(lowering: auto, module: auto, written: Atom): ValueId? {
    const modules = lowering.file.inputs.modules;
    if (!modules.is_code_of_program(lowering.current_module())) return null;
    const read_opt = builtinNamed(lowering.file, written, module);
    if (read_opt == null) return null;
    const read = read_opt.?;
    if (read.is_node_builtin && !modules.may_be_mocked(module)) return null;
    const get_builtin = lowering.emit_builtin_itself(BuiltinId.ProcessGetBuiltinModule);
    const args: [1]ValueId = [emitText(lowering, read.name)];
    return lowering.emit_call_plain(get_builtin, args[0..1]);
}

/// Emit the final `require` action for `Module`, `Computed`, `Failed`, or `Erased` answers.
pub fn emitRequireOfAnswer(
    allocator: std.mem.Allocator,
    lowering: auto,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    switch (site.answer_kind) {
        ANSWER_MODULE => {
            const module = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
            const outer = lowering.builder.set_tail_position(lowering.is_call_in_tail_position);
            const reloadable = mayLoadAgain(lowering, module);
            let required = lowering.builder.@"undefined"();
            if (site.plan != null && !reloadable) {
                required = emitPlannedRequire(lowering, site.plan.?);
            } else if (site.specifier_kind == SPECIFIER_CONSTANT) {
                const text = lowering.file.intern_atom(site.specifier_atom);
                required = emitRequireModule(allocator, lowering, module, text)?;
            } else if (plan := site.plan) {
                required = emitPlannedRequire(lowering, plan);
            } else {
                unreachable;
            }
            * = lowering.builder.set_tail_position(outer);
            return required;
        },
        ANSWER_COMPUTED => {
            const spec_val = specifier ?? lowering.builder.@"undefined"();
            const referrer = referrerOf(lowering, site);
            const load = ComputedLoad{ Require: site.form };
            const candidates = lowering.get_computed_candidates_obj();
            return emitComputedLoad(
                allocator,
                lowering,
                load,
                referrer,
                site.specifier_node,
                site,
                spec_val,
                candidates,
            );
        },
        ANSWER_FAILED => {
            if (site.specifier_kind == SPECIFIER_CONSTANT
                && lowering.file.inputs.modules.is_name_without_code_that_mocks_give(site.specifier_atom))
            {
                const name_val = emitNameAsGiven(lowering, site.specifier_atom, specifier);
                return emitRequireByName(lowering, name_val, referrerOf(lowering, site));
            }
            return emitRequireFailure(lowering, site, specifier, site.answer_failure, .PathForRequire);
        },
        else => return lowering.builder.@"undefined"(),
    }
}

/// Convert a runtime path string into a `./...` relative path when it starts with one of the file's own directories.
pub fn emitPathFromOwnDirectory(lowering: auto, text: ValueId): ValueId {
    const directories = lowering.emit_own_directories();
    const spelled = lowering.builder.create_variable(null);
    let done_opt: BlockId? = null;
    const count = directories.len;
    let index: usize = 0;
    while (index < count) : (index += 1) {
        const directory = directories[index];
        const starts_with = lowering.emit_builtin_itself(BuiltinId.StringPrototypeStartsWith);
        const dir_args: [1]ValueId = [directory];
        const is_below = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, text, dir_args[0..1]));
        if (index == 0) {
            lowering.builder.write_variable(spelled, text);
        }
        const below = lowering.create_block();
        if (done_opt == null) done_opt = lowering.create_block();
        const done = done_opt.?;
        const otherwise = if (index + 1 == count) done else lowering.create_block();
        lowering.builder.branch_blocks(is_below, below, otherwise);

        lowering.continue_in(below);
        const length = lowering.emit_get_length(directory);
        const slice_fn = lowering.emit_builtin_itself(BuiltinId.StringPrototypeSlice);
        const slice_args: [1]ValueId = [length];
        let rest = lowering.emit_call_method(slice_fn, text, slice_args[0..1]);
        if (lowering.file.is_windows_platform()) {
            const replace_all = lowering.emit_builtin_itself(BuiltinId.StringPrototypeReplaceAll);
            const rep_args: [2]ValueId = [emitText(lowering, "\\"), emitText(lowering, "/")];
            rest = lowering.emit_call_method(replace_all, rest, rep_args[0..2]);
        }
        const dot_parts: [2]ValueId = [emitText(lowering, "."), rest];
        lowering.builder.write_variable(spelled, lowering.builder.strcat(dot_parts[0..2]));
        lowering.jump(done);

        lowering.continue_in(otherwise);
    }
    return lowering.builder.read_variable(spelled);
}

/// Emit a runtime path-equality check if `node` was folded from a path-building call.
pub fn branchOnPathMadeByCall(
    allocator: std.mem.Allocator,
    lowering: auto,
    specifier_info: auto,
    node: ExprId,
    text: ValueId,
): PathTest?! {
    const written_opt = lowering.extract_constant_atom(specifier_info);
    if (written_opt == null) return null;
    if (!lowering.file.decisions().is_path_made_by_call(node)) return null;
    const is_from_own = lowering.file.is_path_from_own_directory(node);
    return branchOnWrittenPath(allocator, lowering, written_opt.?, is_from_own, text)?;
}

/// Emit runtime equality checks matching `text` against `written` (including `..` parent traversal and Windows separator normalization).
pub fn branchOnWrittenPath(
    allocator: std.mem.Allocator,
    lowering: auto,
    written: Atom,
    is_from_own_directory: bool,
    text: ValueId,
): PathTest! {
    const is_windows = lowering.file.is_windows_platform();
    const separator: []const u8 = if (is_windows) "\\" else "/";
    const bytes = lowering.file.queries.atom_bytes(written);
    if (!is_from_own_directory) {
        const expected = emitText(lowering, bytes);
        const is_as_written = lowering.builder.strict_eq(text, expected);
        const as_written = lowering.create_block();
        const other = lowering.create_block();
        lowering.builder.branch_blocks(is_as_written, as_written, other);
        return PathTest{
            as_written: as_written,
            other: other,
            written: lowering.file.intern_atom(written),
        };
    }

    const directories = lowering.emit_own_directories();
    const written_below = if (bytes.len > 0 && bytes[0] == '.') bytes[1..bytes.len] else bytes;
    let steps_up: usize = 0;
    let cursor = written_below;
    while (std.mem.startsWith(u8, cursor, "/..")) {
        const rest = cursor[3..cursor.len];
        if (rest.len == 0 || rest[0] == '/') {
            steps_up += 1;
            cursor = rest;
        } else {
            break;
        }
    }

    const total_spellings = directories.len * (steps_up + 1);
    let targets_opt: BlockPair? = null;
    let spelling_idx: usize = 0;
    for (base_dir of directories) {
        let rev_step: usize = steps_up + 1;
        while (rev_step > 0) {
            rev_step -= 1;
            const steps_taken = rev_step;
            let directory = base_dir;
            let s: usize = 0;
            while (s < steps_taken) : (s += 1) {
                const sep_args: [1]ValueId = [emitText(lowering, separator)];
                const last_idx_of = lowering.emit_builtin_itself(BuiltinId.StringPrototypeLastIndexOf);
                const end = lowering.emit_call_method(last_idx_of, directory, sep_args[0..1]);
                const slice_args: [2]ValueId = [lowering.builder.integer(0), end];
                const slice_fn = lowering.emit_builtin_itself(BuiltinId.StringPrototypeSlice);
                directory = lowering.emit_call_method(slice_fn, directory, slice_args[0..2]);
            }
            const below_slice = written_below[steps_taken * 3..written_below.len];
            let joined_below = OwnedByteBuf.init(allocator);
            defer joined_below.~init();
            for (ch of below_slice) {
                if (ch == '/') {
                    joined_below.bytes.appendSlice(separator)?;
                } else {
                    joined_below.bytes.append(ch)?;
                }
            }
            const below_val = emitText(lowering, joined_below.bytes.items);
            const cat_parts: [2]ValueId = [directory, below_val];
            const expected = lowering.builder.strcat(cat_parts[0..2]);
            const is_as_written = lowering.builder.strict_eq(text, expected);
            if (targets_opt == null) {
                targets_opt = BlockPair{
                    first: lowering.create_block(),
                    second: lowering.create_block(),
                };
            }
            const as_written = targets_opt.?.first;
            const other = targets_opt.?.second;
            const otherwise = if (spelling_idx + 1 == total_spellings) other else lowering.create_block();

            if (is_windows) {
                const spelled_otherwise = lowering.create_block();
                const spelled_as_text = lowering.create_block();
                lowering.builder.branch_blocks(is_as_written, as_written, spelled_otherwise);

                lowering.continue_in(spelled_otherwise);
                const is_text = lowering.builder.type_test(text, TypeTable.STRING);
                lowering.builder.branch_blocks(is_text, spelled_as_text, otherwise);

                lowering.continue_in(spelled_as_text);
                const replace_all = lowering.emit_builtin_itself(BuiltinId.StringPrototypeReplaceAll);
                const win_args: [2]ValueId = [emitText(lowering, "/"), emitText(lowering, "\\")];
                const with_one_sep = lowering.emit_call_method(replace_all, text, win_args[0..2]);
                const is_same_file = lowering.builder.strict_eq(with_one_sep, expected);
                lowering.builder.branch_blocks(is_same_file, as_written, otherwise);
            } else {
                lowering.builder.branch_blocks(is_as_written, as_written, otherwise);
            }
            if (!otherwise.eql(other)) {
                lowering.continue_in(otherwise);
            }
            spelling_idx += 1;
        }
    }
    const targets = targets_opt.?;
    return PathTest{
        as_written: targets.first,
        other: targets.second,
        written: lowering.file.intern_atom(written),
    };
}

/// Intern `text` bytes and emit a string literal value.
pub fn emitText(lowering: auto, text: []const u8): ValueId {
    const id = lowering.file.intern_bytes(text);
    return lowering.builder.string(id);
}

/// Construct an `Error` with `.code = code` refusing a dynamically altered path expression.
pub fn emitRefusalOfOtherPath(lowering: auto, written: StringId, code: []const u8): ValueId {
    const head = lowering.file.intern_bytes("Cannot load '");
    const tail = lowering.file.intern_bytes(
        "': a function that makes the name (path.join, path.resolve, encodeURIComponent, btoa) was replaced and returned something else. This executable can't load a module from a dynamic path.",
    );
    const parts: [3]ValueId = [
        lowering.builder.string(head),
        lowering.builder.string(written),
        lowering.builder.string(tail),
    ];
    const message = lowering.builder.strcat(parts[0..3]);
    const ctor = lowering.emit_builtin_itself(BuiltinId.Error);
    const args: [1]ValueId = [message];
    const err_obj = lowering.emit_construct_values(ctor, args[0..1], null);
    const code_key = lowering.file.intern_bytes("code");
    lowering.emit_set_text(err_obj, code_key, emitText(lowering, code));
    return err_obj;
}

/// State returned by `prepareBehindTestOfName` and finalized by `finishBehindTestOfName`.
pub struct BehindTestState {
    is_path_alone: bool,
    has_import_branch: bool,
    result_var: LocalVariable,
    done_block: BlockId,
}

/// Emit a computed load guarded by whole-path testing when required.
pub fn emitComputedLoad(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    node: ExprId,
    written: auto,
    specifier: ValueId,
    candidates: auto,
): ValueId! {
    const state = prepareBehindTestOfName(allocator, lowering, load, node, written, specifier)?;
    const analysis = &lowering.file.compiled.analysis;
    const known_of_name = KnownOfName{
        all_names_are_known: candidates.hold_every_name(analysis, written),
        names_no_library_module: state.is_path_alone,
    };
    const loaded = emitLoadAmongCandidates(
        allocator,
        lowering,
        load,
        referrer,
        node,
        known_of_name,
        specifier,
        candidates,
    )?;
    return finishBehindTestOfName(lowering, state, loaded);
}

/// Enter the whole-path test guard if `node` requires runtime verification that `text` is an absolute path.
pub fn prepareBehindTestOfName(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    node: ExprId,
    written: auto,
    text: ValueId,
): BehindTestState! {
    const is_req_or_imp = switch (load) {
        .Require, .Import => true,
        .Resolve => false,
    };
    let why_code: u8 = 0;
    if (is_req_or_imp && !lowering.file.hir.is_none_expr(node)) {
        const files = lowering.file.queries.files();
        why_code = lowering.file.inputs.modules.find_why_name_is_path_alone_code(files, lowering.file.file, node);
    }
    // 0 = None, 1 = Static, 2 = ByTestOfWholePath
    if (why_code != 2) {
        return BehindTestState{
            is_path_alone: why_code != 0,
            has_import_branch: false,
            result_var: 0,
            done_block: BlockId.fromRaw(0),
        };
    }

    const pair = branchOnWholePath(lowering, text);
    const whole_path = pair.first;
    const other = pair.second;
    let written_buf = OwnedByteBuf.init(allocator);
    defer written_buf.~init();
    if (pat := lowering.extract_pattern_specifier(written)) {
        written_buf.bytes.appendSlice(lowering.file.queries.atom_bytes(pat.prefix))?;
        written_buf.bytes.append('*')?;
        written_buf.bytes.appendSlice(lowering.file.queries.atom_bytes(pat.suffix))?;
    } else {
        written_buf.bytes.append('*')?;
    }
    const written_id = lowering.file.intern_bytes(written_buf.bytes.items);

    lowering.continue_in(other);
    const is_import = switch (load) { .Import => true, else => false };
    if (!is_import) {
        const err_val = emitRefusalOfOtherPath(lowering, written_id, "MODULE_NOT_FOUND");
        lowering.builder.throw(err_val);
        lowering.continue_in(whole_path);
        return BehindTestState{
            is_path_alone: true,
            has_import_branch: false,
            result_var: 0,
            done_block: BlockId.fromRaw(0),
        };
    }

    const result_var = lowering.builder.create_variable(null);
    const done_block = lowering.create_block();
    const err_val = emitRefusalOfOtherPath(lowering, written_id, "ERR_MODULE_NOT_FOUND");
    const rejected = emitImportRejectedByLoader(lowering, err_val);
    lowering.builder.write_variable(result_var, rejected);
    lowering.jump(done_block);

    lowering.continue_in(whole_path);
    return BehindTestState{
        is_path_alone: true,
        has_import_branch: true,
        result_var: result_var,
        done_block: done_block,
    };
}

/// Finalize the merge block opened by `prepareBehindTestOfName` for dynamic `import()` loads.
pub fn finishBehindTestOfName(lowering: auto, state: BehindTestState, loaded: ValueId): ValueId {
    if (!state.has_import_branch) return loaded;
    lowering.builder.write_variable(state.result_var, loaded);
    lowering.jump(state.done_block);
    lowering.continue_in(state.done_block);
    return lowering.builder.read_variable(state.result_var);
}

/// Branch on whether `text` is a string starting with an absolute path prefix (`/` on POSIX, `:` at 1 or `\` at 0 on Windows).
pub fn branchOnWholePath(lowering: auto, text: ValueId): BlockPair {
    const is_text_block = lowering.create_block();
    const whole_path = lowering.create_block();
    const other = lowering.create_block();
    const is_text = lowering.builder.type_test(text, TypeTable.STRING);
    lowering.builder.branch_blocks(is_text, is_text_block, other);

    lowering.continue_in(is_text_block);
    const starts_with = lowering.emit_builtin_itself(BuiltinId.StringPrototypeStartsWith);
    if (lowering.file.is_windows_platform()) {
        const colon_args: [2]ValueId = [emitText(lowering, ":"), lowering.builder.integer(1)];
        const is_drive = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, text, colon_args[0..2]));
        const check_unc = lowering.create_block();
        lowering.builder.branch_blocks(is_drive, whole_path, check_unc);

        lowering.continue_in(check_unc);
        const unc_args: [1]ValueId = [emitText(lowering, "\\")];
        const is_unc = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, text, unc_args[0..1]));
        lowering.builder.branch_blocks(is_unc, whole_path, other);
    } else {
        const slash_args: [1]ValueId = [emitText(lowering, "/")];
        const is_abs = lowering.builder.to_boolean(lowering.emit_call_method(starts_with, text, slash_args[0..1]));
        lowering.builder.branch_blocks(is_abs, whole_path, other);
    }
    return BlockPair{ first: whole_path, second: other };
}

/// Emit a computed load among `candidates`, branching on stored loader hooks when applicable.
pub fn emitLoadAmongCandidates(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    node: ExprId,
    known_of_name: KnownOfName,
    specifier: ValueId,
    candidates: auto,
): ValueId! {
    const modules = lowering.file.inputs.modules;
    let asks_nobody = false;
    switch (load) {
        .Import => asks_nobody = true,
        .Require form => asks_nobody = (form == .SkipsCache),
        .Resolve => {},
    }
    const is_written_out = !lowering.file.hir.is_none_expr(node)
        && lowering.file.is_name_written_out(node);
    const files_ask = asksLoaderFunctions(lowering);
    const is_req_load = switch (load) { .Require => true, else => false };

    let asked_by_name = SpelledModuleList.init(allocator);
    defer asked_by_name.~init();
    if (is_written_out) {
        for (it of candidates.spelled_modules()) {
            const mod_ref = lowering.make_module_ref(it.module_kind, it.module_id);
            let is_asked = files_ask;
            if (lowering.is_bun_or_bun_test(mod_ref)) {
                is_asked = !is_req_load;
            } else if (lowering.is_runtime_module(mod_ref)) {
                is_asked = true;
            }
            if (is_asked) {
                asked_by_name.items.append(it)?;
            }
        }
    }

    if (asks_nobody
        || (is_written_out && asked_by_name.items.items.len == 0)
        || !modules.computed_names_ask_loader_functions()
        || !modules.is_code_of_program(lowering.current_module()))
    {
        return emitLoadOfWhatBuildFound(allocator, lowering, load, referrer, node, known_of_name, specifier, candidates);
    }

    const are_stored = lowering.builder.are_loader_functions_stored();
    const answer_var = lowering.builder.create_variable(null);
    const first_blk = lowering.create_block();
    const second_blk = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch_blocks(are_stored, first_blk, second_blk);
    const prev_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = false;

    lowering.continue_in(first_blk);
    let first_res = lowering.builder.@"undefined"();
    if (is_written_out) {
        first_res = emitChoiceOfWrittenNamesForLoaderFunctions(
            allocator,
            lowering,
            load,
            referrer,
            node,
            known_of_name,
            specifier,
            candidates,
            asked_by_name.items.items,
        )?;
    } else {
        first_res = emitLoadByName(lowering, load, referrer, specifier, known_of_name);
    }
    lowering.builder.write_variable(answer_var, first_res);
    lowering.jump(done);

    lowering.continue_in(second_blk);
    const second_res = emitLoadOfWhatBuildFound(
        allocator,
        lowering,
        load,
        referrer,
        node,
        known_of_name,
        specifier,
        candidates,
    )?;
    lowering.builder.write_variable(answer_var, second_res);
    lowering.jump(done);

    lowering.is_call_in_tail_position = prev_tail;
    lowering.continue_in(done);
    return lowering.builder.read_variable(answer_var);
}

/// Dispatch written candidate names to custom loader functions while falling back for all others.
pub fn emitChoiceOfWrittenNamesForLoaderFunctions(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    node: ExprId,
    known_of_name: KnownOfName,
    specifier: ValueId,
    candidates: auto,
    asked_by_name: []const SpelledModule,
): ValueId! {
    const result = lowering.builder.create_variable(null);
    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    let arms = std.array_list.Managed(BlockId).init(allocator);
    defer arms.deinit();
    strings.ensureTotalCapacity(asked_by_name.len)?;
    arms.ensureTotalCapacity(asked_by_name.len)?;
    for (spelled of asked_by_name) {
        strings.append(lowering.file.intern_atom(spelled.spelling))?;
        arms.append(lowering.create_block())?;
    }
    const otherwise = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.switch_string_blocks(specifier, strings.items, arms.items, otherwise);

    let idx: usize = 0;
    while (idx < asked_by_name.len) : (idx += 1) {
        const spelled = asked_by_name[idx];
        lowering.continue_in(arms.items[idx]);
        const mod_ref = lowering.make_module_ref(spelled.module_kind, spelled.module_id);
        const asked = emitNameForLoaderFunctions(lowering, mod_ref, spelled.spelling, null);
        const loaded = emitLoadByName(lowering, load, referrer, asked, known_of_name);
        lowering.builder.write_variable(result, loaded);
        lowering.jump(done);
    }
    lowering.continue_in(otherwise);
    const found = emitLoadOfWhatBuildFound(
        allocator,
        lowering,
        load,
        referrer,
        node,
        known_of_name,
        specifier,
        candidates,
    )?;
    lowering.builder.write_variable(result, found);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// Emit string-switch dispatch across build-resolved candidate modules, with path normalization fallback.
pub fn emitLoadOfWhatBuildFound(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    node: ExprId,
    known_of_name: KnownOfName,
    specifier: ValueId,
    candidates: auto,
): ValueId! {
    const raw_spelled = candidates.spelled_modules();
    let linked = SpelledModuleList.init(allocator);
    defer linked.~init();
    let has_left_to_loader = false;
    for (it of raw_spelled) {
        if (it.is_left_to_loader) {
            has_left_to_loader = true;
            break;
        }
    }
    let active_spelled = raw_spelled;
    if (has_left_to_loader) {
        for (it of raw_spelled) {
            if (!it.is_left_to_loader) linked.items.append(it)?;
        }
        active_spelled = linked.items.items;
    }

    if (form := lowering.file.find_resolved_form(node)) {
        const ans = AnswersOfResolver{
            form: form,
            spelled_modules: active_spelled,
            known_of_name: known_of_name,
        };
        return emitLoadByAnswerOfResolver(allocator, lowering, load, referrer, specifier, ans);
    }

    const every_opt = findModulesOfEveryValue(allocator, lowering.file, node, active_spelled)?;
    let has_every = false;
    let every_list = SpelledModuleList.init(allocator);
    defer every_list.~init();
    if (ev := every_opt) {
        every_list.~init();
        every_list = move ev;
        has_every = true;
        active_spelled = every_list.items.items;
    }
    if (active_spelled.len == 0) {
        return emitLoadByName(lowering, load, referrer, specifier, known_of_name);
    }

    const result = lowering.builder.create_variable(null);
    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    let arms = std.array_list.Managed(BlockId).init(allocator);
    defer arms.deinit();
    let edges = std.array_list.Managed(BlockId).init(allocator);
    defer edges.deinit();
    let cases = PathCaseList.init(allocator);
    defer cases.~init();

    strings.ensureTotalCapacity(active_spelled.len)?;
    arms.ensureTotalCapacity(active_spelled.len)?;
    edges.ensureTotalCapacity(active_spelled.len)?;
    for (spelled of active_spelled) {
        const arm = lowering.create_block();
        strings.append(lowering.file.intern_atom(spelled.spelling))?;
        arms.append(arm)?;
        edges.append(arm)?;
        let pbuf = OwnedByteBuf.init(allocator);
        errdefer pbuf.~init();
        pbuf.bytes.appendSlice(lowering.file.queries.atom_bytes(spelled.spelling))?;
        cases.items.append(PathCaseEntry{ path: move pbuf, arm: arm })?;
    }

    let otherwise = lowering.create_block();
    const done = lowering.create_block();
    let spelled_val = specifier;
    if (lowering.file.is_path_from_own_directory(node)) {
        const joined = lowering.file.find_paths_joined_out_of_own_directory(active_spelled);
        for (entry of joined) {
            const target_arm = arms.items[entry.candidate];
            strings.append(lowering.file.intern_bytes(entry.path))?;
            edges.append(target_arm)?;
            let pbuf = OwnedByteBuf.init(allocator);
            errdefer pbuf.~init();
            pbuf.bytes.appendSlice(entry.path)?;
            cases.items.append(PathCaseEntry{ path: move pbuf, arm: target_arm })?;
        }
        spelled_val = emitPathFromOwnDirectory(lowering, specifier);
    }
    lowering.builder.switch_string_blocks(spelled_val, strings.items, edges.items, otherwise);
    if (!has_every && !known_of_name.all_names_are_known) {
        otherwise = switchOnNormalizedPath(allocator, lowering, otherwise, spelled_val, &cases)?;
    }

    let idx: usize = 0;
    while (idx < active_spelled.len) : (idx += 1) {
        lowering.continue_in(arms.items[idx]);
        const loaded = emitLoadOfCandidate(allocator, lowering, load, active_spelled[idx])?;
        lowering.builder.write_variable(result, loaded);
        lowering.jump(done);
    }

    lowering.continue_in(otherwise);
    if (has_every) {
        lowering.builder.unreachable();
    } else {
        const loaded = emitLoadByName(lowering, load, referrer, specifier, known_of_name);
        lowering.builder.write_variable(result, loaded);
        lowering.jump(done);
    }

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// `"./plugins/" + name`, where the name is `./a` or `/a`. Returns the block for a name that is still none of the cases.
pub fn switchOnNormalizedPath(
    allocator: std.mem.Allocator,
    lowering: auto,
    missed: BlockId,
    name: ValueId,
    cases: *PathCaseList,
): BlockId! {
    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    let edges = std.array_list.Managed(BlockId).init(allocator);
    defer edges.deinit();
    let seen = std.array_list.Managed(OwnedByteBuf).init(allocator);
    defer {
        for (*s of seen.items) { s.~init(); }
        seen.deinit();
    }

    for (entry of cases.items.items) {
        const raw = entry.path.bytes.items;
        if (raw.len == 0 || (raw[0] != '.' && raw[0] != '/')) continue;
        let norm = normalizePathSegments(allocator, raw)?;
        let already = false;
        for (prev of seen.items) {
            if (std.mem.eql(u8, prev.bytes.items, norm.bytes.items)) {
                already = true;
                break;
            }
        }
        if (already) {
            norm.~init();
        } else {
            const text_id = lowering.file.intern_bytes(norm.bytes.items);
            strings.append(text_id)?;
            edges.append(entry.arm)?;
            seen.append(move norm)?;
        }
    }
    if (strings.items.len == 0) return missed;

    const of_text = lowering.create_block();
    const otherwise = lowering.create_block();
    lowering.continue_in(missed);
    const is_text = lowering.builder.type_test(name, TypeTable.STRING);
    lowering.builder.branch_blocks(is_text, of_text, otherwise);

    lowering.continue_in(of_text);
    const replace_all = lowering.emit_builtin_itself(BuiltinId.StringPrototypeReplaceAll);
    const r0_args: [2]ValueId = [emitText(lowering, "/"), emitText(lowering, "\x00/")];
    const r1_args: [2]ValueId = [emitText(lowering, "/.\x00"), emitText(lowering, "")];
    const r2_args: [2]ValueId = [emitText(lowering, "/\x00"), emitText(lowering, "")];
    const r3_args: [2]ValueId = [emitText(lowering, "\x00/"), emitText(lowering, "/")];
    let path_val = lowering.emit_call_method(replace_all, name, r0_args[0..2]);
    path_val = lowering.emit_call_method(replace_all, path_val, r1_args[0..2]);
    path_val = lowering.emit_call_method(replace_all, path_val, r2_args[0..2]);
    path_val = lowering.emit_call_method(replace_all, path_val, r3_args[0..2]);
    lowering.builder.switch_string_blocks(path_val, strings.items, edges.items, otherwise);
    return otherwise;
}

fn normalizePathSegments(allocator: std.mem.Allocator, input: []const u8): OwnedByteBuf! {
    let s1 = replaceAllBytes(allocator, input, "/", "\x00/")?;
    defer s1.~init();
    let s2 = replaceAllBytes(allocator, s1.bytes.items, "/.\x00", "")?;
    defer s2.~init();
    let s3 = replaceAllBytes(allocator, s2.bytes.items, "/\x00", "")?;
    defer s3.~init();
    return replaceAllBytes(allocator, s3.bytes.items, "\x00/", "/");
}

fn replaceAllBytes(allocator: std.mem.Allocator, haystack: []const u8, needle: []const u8, rep: []const u8): OwnedByteBuf! {
    let out = OwnedByteBuf.init(allocator);
    errdefer out.~init();
    let i: usize = 0;
    while (i < haystack.len) {
        if (i + needle.len <= haystack.len && std.mem.eql(u8, haystack[i..i + needle.len], needle)) {
            out.bytes.appendSlice(rep)?;
            i += needle.len;
        } else {
            out.bytes.append(haystack[i])?;
            i += 1;
        }
    }
    return move out;
}

/// Emit the load action for a single matched `SpelledModule` candidate.
pub fn emitLoadOfCandidate(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    spelled: SpelledModule,
): ValueId! {
    const module = lowering.make_module_ref(spelled.module_kind, spelled.module_id);
    switch (load) {
        .Require form => {
            const written = spelled.spelling;
            if (form == .SkipsCache) {
                if (found := tryEmitCallOfGetBuiltinModule(lowering, module, written)) return found;
            }
            if (form != .SkipsCache) {
                if (cached := tryEmitNameThatEntryInCacheMayAnswer(lowering, module, written)) {
                    const referrer = lowering.file.module_id();
                    if (form != .ReadByTranspiler) {
                        return emitRequireByName(lowering, cached.text, referrer);
                    }
                    return emitRequireBesideEntryInCacheForCandidate(
                        allocator,
                        lowering,
                        cached,
                        referrer,
                        module,
                        written,
                    );
                }
            }
            const spelling = lowering.file.intern_atom(written);
            return emitRequireOfCandidate(allocator, lowering, module, spelling);
        },
        .Import imp => {
            const opts: ValueId? = if (imp.phase == null) imp.options else null;
            return emitImportThroughFacade(lowering, module, opts);
        },
        .Resolve => return emitResolveOfName(lowering, spelled.spelling, null, module, .Path),
    }
}

/// Match a runtime value produced by `require.resolve` / `import.meta.resolve` / `new URL(...)` against build-time candidates.
pub fn emitLoadByAnswerOfResolver(
    allocator: std.mem.Allocator,
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    answer: ValueId,
    candidates: AnswersOfResolver,
): ValueId! {
    const form = candidates.form;
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    const is_object = form == .UrlObject && candidates.spelled_modules.len > 0;
    const is_import = switch (load) { .Import => true, else => false };

    let text = answer;
    let specifier = answer;
    if (is_object) {
        if (is_import) {
            text = emitTextOfImportedObject(lowering, answer, result, done);
            specifier = text;
        } else {
            const href_id = lowering.file.intern_bytes("href");
            text = lowering.emit_get_text(answer, href_id);
            specifier = answer;
        }
    }

    let stands_for = StandsForMap.init(allocator);
    defer stands_for.~init();
    for (spelled of candidates.spelled_modules) {
        const pair = lowering.file.find_url_and_name_joined_to_own_url(spelled, form);
        if (u := pair.url) stands_for.record(u, spelled.module_kind, spelled.module_id)?;
        if (j := pair.joined) stands_for.record(j, spelled.module_kind, spelled.module_id)?;
        for (esc of lowering.file.find_escaped_urls(spelled, form)) {
            stands_for.record(esc, spelled.module_kind, spelled.module_id)?;
        }
    }

    for (spelled of candidates.spelled_modules) {
        const mod_ref = lowering.make_module_ref(spelled.module_kind, spelled.module_id);
        const answer_for_candidate = emitPathFoundAtBuild(lowering, spelled.spelling, null, mod_ref, form);
        const is_candidate = lowering.builder.strict_eq(text, answer_for_candidate);
        const candidate_blk = lowering.create_block();
        let other = lowering.create_block();
        lowering.builder.branch_blocks(is_candidate, candidate_blk, other);

        let url_of_source: ([]const u8)? = null;
        if (form == .Url || form == .UrlObject) {
            url_of_source = lowering.file.find_url_of_source(mod_ref);
        }
        const has_path_on_disk = lowering.file.has_source_path_of(mod_ref)
            || isPathOfFileLeftOnDisk(lowering.file, spelled.spelling, mod_ref);
        if (url_of_source != null || (form == .Path && has_path_on_disk)) {
            lowering.continue_in(other);
            const other_answer = if (u := url_of_source)
                emitText(lowering, u)
            else
                emitPathInProgram(lowering, spelled.spelling, null, mod_ref, .Path);
            const is_match = lowering.builder.strict_eq(text, other_answer);
            other = lowering.create_block();
            lowering.builder.branch_blocks(is_match, candidate_blk, other);
        }

        const pair = lowering.file.find_url_and_name_joined_to_own_url(spelled, form);
        if (j := pair.joined) {
            let same_as_url = false;
            if (u := pair.url) same_as_url = std.mem.eql(u8, u, j);
            if (!same_as_url && stands_for.isUnique(j)) {
                lowering.continue_in(other);
                const is_match = lowering.builder.strict_eq(text, emitText(lowering, j));
                other = lowering.create_block();
                lowering.builder.branch_blocks(is_match, candidate_blk, other);
            }
        }
        for (esc of lowering.file.find_escaped_urls(spelled, form)) {
            let same_as_url = false;
            if (u := pair.url) same_as_url = std.mem.eql(u8, u, esc);
            if (!same_as_url && stands_for.isUnique(esc)) {
                lowering.continue_in(other);
                const is_match = lowering.builder.strict_eq(text, emitText(lowering, esc));
                other = lowering.create_block();
                lowering.builder.branch_blocks(is_match, candidate_blk, other);
            }
        }

        lowering.continue_in(candidate_blk);
        const loaded = emitLoadOfCandidate(allocator, lowering, load, spelled)?;
        lowering.builder.write_variable(result, loaded);
        lowering.jump(done);

        lowering.continue_in(other);
    }

    const fallback = emitLoadByName(lowering, load, referrer, specifier, candidates.known_of_name);
    lowering.builder.write_variable(result, fallback);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// Convert `object` to string inside a try/catch that turns thrown errors into a rejected Promise.
pub fn emitTextOfImportedObject(
    lowering: auto,
    object: ValueId,
    result: LocalVariable,
    done: BlockId,
): ValueId {
    const converted = lowering.create_block();
    const handler = lowering.begin_handler();
    const text = lowering.builder.to_string(object);
    lowering.end_handler(handler);
    lowering.jump(converted);

    lowering.continue_in(handler.block());
    const caught = lowering.builder.catch_value();
    const rejected = emitSettledPromise(lowering, BuiltinId.PromiseReject, caught);
    lowering.builder.write_variable(result, rejected);
    lowering.jump(done);

    lowering.continue_in(converted);
    return text;
}

/// Emit a dynamic runtime load (`require_dynamic`, `import_by_name`, or `resolve_dynamic`).
pub fn emitLoadByName(
    lowering: auto,
    load: ComputedLoad,
    referrer: ModuleId,
    specifier: ValueId,
    known: KnownOfName,
): ValueId {
    switch (load) {
        .Require => {
            const requirer_object = lowering.find_requirer_object();
            return lowering.builder.require_dynamic(
                specifier,
                referrer,
                requirer_object,
                known.all_names_are_known,
                known.names_no_library_module,
            );
        },
        .Import imp => return emitImportByName(lowering, specifier, imp.options, imp.phase, known),
        .Resolve => return emitResolveDynamic(lowering, specifier, referrer, .Path),
    }
}

/// Emit the module name left for bundler plugins when `may_have_plugins` is active.
pub fn emitNameThatBundlerLeaves(lowering: auto, site: AnsweredSite, given: ValueId?): ValueId? {
    if (site.answer_kind == ANSWER_COMPUTED) {
        return given ?? lowering.builder.@"undefined"();
    }
    if (site.answer_kind != ANSWER_MODULE || site.specifier_kind != SPECIFIER_CONSTANT) {
        return null;
    }
    const name = site.specifier_atom;
    if (!lowering.file.is_name_written_out(site.specifier_node)) {
        return emitNameAsGiven(lowering, name, given);
    }
    const mod_ref = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
    const file_opt = lowering.module_ref_file(mod_ref);
    if (file_opt == null) return null;
    if (path := lowering.file.inputs.sources.source_path(file_opt.?)) {
        if (!lowering.file.is_portable_absolute(lowering.file.queries.atom_bytes(name))) {
            return emitText(lowering, path);
        }
    }
    return emitNameAsGiven(lowering, name, given);
}

/// Emit `require.resolve(specifier)` across plugins, loader hooks, computed candidates, and failures.
pub fn emitRequireResolve(
    allocator: std.mem.Allocator,
    lowering: auto,
    site: AnsweredSite,
    specifier: ValueId?,
): ValueId! {
    if (lowering.file.inputs.may_have_plugins) {
        if (name := emitNameThatBundlerLeaves(lowering, site, specifier)) {
            return emitResolveDynamic(lowering, name, referrerOf(lowering, site), .Path);
        }
    }
    switch (site.answer_kind) {
        ANSWER_MODULE => {
            std.debug.assert(site.specifier_kind == SPECIFIER_CONSTANT);
            const module = lowering.make_module_ref(site.answer_module_kind, site.answer_module_id);
            if (!asksLoaderFunctions(lowering)) {
                return emitResolveModule(lowering, site, specifier, module, .Path);
            }
            const referrer = referrerOf(lowering, site);
            const are_stored = lowering.builder.are_loader_functions_stored();
            const answer_var = lowering.builder.create_variable(null);
            const first_blk = lowering.create_block();
            const second_blk = lowering.create_block();
            const done = lowering.create_block();
            lowering.builder.branch_blocks(are_stored, first_blk, second_blk);
            const prev_tail = lowering.is_call_in_tail_position;
            lowering.is_call_in_tail_position = false;

            lowering.continue_in(first_blk);
            const name_val = emitNameForLoaderFunctions(lowering, module, site.specifier_atom, specifier);
            lowering.builder.write_variable(answer_var, emitResolveDynamic(lowering, name_val, referrer, .Path));
            lowering.jump(done);

            lowering.continue_in(second_blk);
            lowering.builder.write_variable(answer_var, emitResolveModule(lowering, site, specifier, module, .Path));
            lowering.jump(done);

            lowering.is_call_in_tail_position = prev_tail;
            lowering.continue_in(done);
            return lowering.builder.read_variable(answer_var);
        },
        ANSWER_COMPUTED => {
            const spec_val = specifier ?? lowering.builder.@"undefined"();
            const referrer = referrerOf(lowering, site);
            const candidates = lowering.get_computed_candidates_obj();
            return emitComputedLoad(
                allocator,
                lowering,
                .Resolve,
                referrer,
                site.specifier_node,
                site,
                spec_val,
                candidates,
            );
        },
        ANSWER_FAILED => {
            if (site.specifier_kind == SPECIFIER_CONSTANT
                && !lowering.file.inputs.modules.failure_is_refusal_of_package_json(site.answer_failure))
            {
                const spec_val = emitNameAsGiven(lowering, site.specifier_atom, specifier);
                return emitResolveDynamic(lowering, spec_val, referrerOf(lowering, site), .Path);
            }
            return emitRequireFailure(lowering, site, specifier, site.answer_failure, .Path);
        },
        else => return lowering.builder.@"undefined"(),
    }
}

/// Resolve a constant-specifier `AnsweredSite` to a path or URL string.
pub fn emitResolveModule(
    lowering: auto,
    site: AnsweredSite,
    given: ValueId?,
    module: auto,
    form: ResolvedForm,
): ValueId {
    std.debug.assert(site.specifier_kind == SPECIFIER_CONSTANT);
    return emitResolveOfName(lowering, site.specifier_atom, given, module, form);
}

/// Resolve `name` against `module`, deferring absolute source paths to runtime `resolve_dynamic`.
pub fn emitResolveOfName(
    lowering: auto,
    name: Atom,
    given: ValueId?,
    module: auto,
    form: ResolvedForm,
): ValueId {
    const is_path = lowering.file.is_portable_absolute(lowering.file.queries.atom_bytes(name));
    if (is_path && form == .Path && lowering.file.has_source_path_of(module)) {
        const spec_val = emitNameAsGiven(lowering, name, given);
        return emitResolveDynamic(lowering, spec_val, lowering.file.module_id(), .Path);
    }
    return emitPathFoundAtBuild(lowering, name, given, module, form);
}

/// Emit the build-time resolved path for a builtin, source file, or on-disk file, falling back to program path.
pub fn emitPathFoundAtBuild(
    lowering: auto,
    name: Atom,
    given: ValueId?,
    module: auto,
    form: ResolvedForm,
): ValueId {
    if (form == .Path) {
        if (asked := builtinNameAsAsked(lowering.file, name, module)) {
            return emitText(lowering, asked);
        }
        if (file_id := lowering.module_ref_file(module)) {
            if (path := lowering.file.inputs.sources.source_path(file_id)) {
                return emitText(lowering, path);
            }
        }
        if (isPathOfFileLeftOnDisk(lowering.file, name, module)) {
            return emitText(lowering, lowering.file.resolve_disk_path(lowering.file.queries.atom_bytes(name)));
        }
    }
    return emitPathInProgram(lowering, name, given, module, form);
}

/// Emit `resolve_module` inside the compiled program (or `resolve_dynamic` for outside external files).
pub fn emitPathInProgram(
    lowering: auto,
    name: Atom,
    given: ValueId?,
    module: auto,
    form: ResolvedForm,
): ValueId {
    const is_path = lowering.file.is_portable_absolute(lowering.file.queries.atom_bytes(name));
    const name_id = lowering.file.intern_atom(name);
    const referrer = lowering.file.module_id();
    const is_host_value = lowering.file.inputs.modules.external_kind_is_host_value(module);
    const is_file_outside = lowering.is_external_module(module) && (is_path || !is_host_value);
    if (is_file_outside && form == .Path) {
        const spec_val = given ?? lowering.builder.string(name_id);
        return emitResolveDynamic(lowering, spec_val, referrer, .Path);
    }
    const mod_id = lowering.file.fragment.declare_module(module);
    return lowering.builder.resolve_module(mod_id, referrer, name_id, form != .Path);
}

/// Emit dynamic resolution with goal flags (`is_url`, `for_require`).
pub fn emitResolveDynamic(
    lowering: auto,
    specifier: ValueId,
    referrer: ModuleId,
    goal: ResolveGoal,
): ValueId {
    return lowering.builder.resolve_dynamic(
        specifier,
        referrer,
        goal == .Url,
        goal == .PathForRequire,
    );
}

/// Determine the referrer `ModuleId` for `site`.
pub fn referrerOf(lowering: auto, site: AnsweredSite): ModuleId {
    if (file_id := site.resolved_from) {
        return lowering.file.fragment.declare_module_file(file_id);
    }
    return lowering.file.module_id();
}

/// Emit a `require` or `require.resolve` failure, first probing dynamic resolution for constant specifiers.
pub fn emitRequireFailure(
    lowering: auto,
    site: AnsweredSite,
    given: ValueId?,
    failure: ModuleFailureId,
    goal: ResolveGoal,
): ValueId {
    if (site.specifier_kind == SPECIFIER_CONSTANT) {
        const spec_val = emitNameAsGiven(lowering, site.specifier_atom, given);
        * = emitResolveDynamic(lowering, spec_val, referrerOf(lowering, site), goal);
    }
    return emitModuleFailure(lowering, failure, ModuleRequestKind.Require);
}

/// Return `given` if already lowered, otherwise emit the interned string literal for `spelled`.
pub fn emitNameAsGiven(lowering: auto, spelled: Atom, given: ValueId?): ValueId {
    if (v := given) return v;
    return lowering.builder.string(lowering.file.intern_atom(spelled));
}

/// Throw a declared `ModuleFailureId` and transition to a fresh unreachable block.
pub fn emitModuleFailure(lowering: auto, failure: ModuleFailureId, kind: ModuleRequestKind): ValueId {
    const id = lowering.file.fragment.declare_module_failure(failure);
    lowering.builder.throw_module_failure(id, kind == ModuleRequestKind.Require);
    lowering.builder.unreachable();
    lowering.begin_unreachable_block();
    return lowering.builder.@"undefined"();
}

/// Emit `Promise.resolve(value)` or `Promise.reject(value)`.
pub fn emitSettledPromise(lowering: auto, method: BuiltinId, value: ValueId): ValueId {
    const method_fn = lowering.emit_builtin_itself(method);
    const promise = lowering.emit_builtin_itself(BuiltinId.Promise);
    const args: [1]ValueId = [value];
    return lowering.emit_call_method(method_fn, promise, args[0..1]);
}

/// Emit a rejected dynamic import Promise wrapping `failure`.
pub fn emitRejectedImport(lowering: auto, failure: ModuleFailureId): ValueId {
    const id = lowering.file.fragment.declare_module_failure(failure);
    const handler = lowering.begin_handler();
    lowering.builder.throw_module_failure(id, false);
    lowering.builder.unreachable();
    lowering.begin_unreachable_block();
    lowering.end_handler(handler);

    lowering.continue_in(handler.block());
    const caught = lowering.builder.catch_value();
    return emitImportRejectedByLoader(lowering, caught);
}

/// Call `CompilerHelpers.importRejectedByLoader(error_val)`.
pub fn emitImportRejectedByLoader(lowering: auto, error_val: ValueId): ValueId {
    const args: [1]ValueId = [error_val];
    return lowering.emit_builtin_call(BuiltinId.CompilerHelpersImportRejectedByLoader, args[0..1]);
}

/// Lower a module call whose callee is statically known (no runtime guard needed).
pub fn lowerUntestedCall(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    arguments: auto,
    operation: ModuleOperation,
    site: AnsweredSite,
): ValueId! {
    const hir = lowering.file.hir;
    const first: ExprId? = if (arguments.len > 0) hir.id_at(arguments, 0) else null;
    let specifier: ValueId? = null;
    if (first != null && site.form == .ArmReadByTranspiler) {
        specifier = lowerNameAsTranspilerPrintsIt(lowering, first.?, operation != .RequireResolve);
    } else {
        specifier = lowerComputedSpecifier(lowering, lowering.reconstruct_answer(site), first);
    }
    lowerArgumentsForEffect(lowering, arguments, 1);
    lowering.set_position(lowering.file.load_position(call));
    return emitOperation(allocator, lowering, operation, site, specifier);
}

/// Lower a conditional specifier expression rewriting transpiler-only arms.
pub fn lowerNameAsTranspilerPrintsIt(lowering: auto, name: ExprId, joins_texts: bool): ValueId {
    const printed = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    lowerArmsAsTranspilerPrintsThem(lowering, name, joins_texts, printed, done);
    lowering.continue_in(done);
    return lowering.builder.read_variable(printed);
}

/// Recursively lower conditional arms of `name`, substituting transpiler-printed builtin texts where eligible.
pub fn lowerArmsAsTranspilerPrintsThem(
    lowering: auto,
    name_raw: ExprId,
    joins_texts: bool,
    printed: LocalVariable,
    done: BlockId,
) {
    const name = lowering.file.hir.skip_type_assertions(name_raw);
    const arms = lowering.begin_conditional_arms(name, false);
    let idx: usize = 0;
    while (idx < arms.len) : (idx += 1) {
        const arm = lowering.enter_conditional_arm(arms, idx);
        const inner = lowering.file.hir.skip_type_assertions(arm);
        const is_choice = switch (lowering.file.hir.exprAt(inner).kind) { .Cond => true, else => false };
        if (text := findNamePrintedByTranspiler(lowering.file, inner, joins_texts)) {
            lowering.builder.write_variable(printed, emitText(lowering, text));
            lowering.jump(done);
        } else if (is_choice && inner != name && !lowering.file.is_statically_resolved(inner)) {
            lowerArmsAsTranspilerPrintsThem(lowering, inner, joins_texts, printed, done);
        } else {
            const value = lowering.lower_expression(arm);
            lowering.builder.write_variable(printed, value);
            lowering.jump(done);
        }
    }
}

/// Lower the first specifier argument, preserving its value only when needed at runtime and evaluating for effects otherwise.
pub fn lowerComputedSpecifier(lowering: auto, answer: auto, specifier: ExprId?): ValueId? {
    if (specifier == null) return null;
    const argument = specifier.?;
    switch (answer) {
        .Computed => return lowering.lower_expression(argument),
        .Module, .Failed, .Erased => {
            const is_named_in_error = switch (answer) {
                .Failed => lowering.file.is_path_from_own_directory(argument),
                else => isWholePathForLoader(lowering.file, answer, argument),
            };
            const is_asked_of_plugins = lowering.file.inputs.may_have_plugins
                && lowering.file.is_path_from_own_directory(argument);
            if (is_named_in_error
                || is_asked_of_plugins
                || lowering.file.decisions().is_path_made_by_call(argument))
            {
                return lowering.lower_expression(argument);
            }
            lowering.lower_taken_value_for_effect(argument);
            return null;
        },
    }
}

/// Evaluate trailing arguments starting at `start` purely for side effects.
pub fn lowerArgumentsForEffect(lowering: auto, arguments: auto, start: usize) {
    const hir = lowering.file.hir;
    let index: usize = start;
    while (index < arguments.len) : (index += 1) {
        lowering.lower_taken_value_for_effect(hir.id_at(arguments, index));
    }
}

/// Returns true if the options of a `require` say nothing that its candidates don't hold already.
pub fn hasSettledType(hir: auto, site: auto, names: auto, given: auto): bool {
    if (given.len != 2) return false;
    const attr_opt = site.attributes_opt();
    if (attr_opt == null || hir.id_at(given, 1) != attr_opt.?) return false;
    for (n of names) {
        if (!n.is_constant()) return false;
    }
    return hir.is_import_attribute_settled_type(site.attributes);
}

/// Map an `ImportSite` and its `SiteAnswer` to the `ModuleOperation` it lowers to, if any.
pub fn findOperation(
    site: auto,
    answer: auto,
    argument_count: usize,
    is_type_settled: bool,
): ModuleOperation? {
    if (site.is_require_or_import_meta_require()) {
        if (answer.is_computed() && argument_count > 1 && !is_type_settled) return null;
        return .Require;
    }
    if (site.is_get_builtin_module_kind()) {
        if (answer.is_module() || answer.is_erased()) return .Require;
        return null;
    }
    if (site.is_require_resolve_kind()) return .RequireResolve;
    if (site.is_import_meta_resolve_kind()) {
        if (answer.is_external()) return null;
        if (answer.is_module() && site.consults_resolver && argument_count == 1) return .ImportMetaResolve;
        if (answer.is_computed() && argument_count == 1 && !site.specifier.is_constant()) {
            return .ImportMetaResolve;
        }
        return null;
    }
    return null;
}

/// Lower a module call guarded by a runtime `CalleeTest`, falling back to a dynamic call on mismatch.
pub fn lowerTestedCall(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    chain_exit: BlockId?,
    test_kind: CalleeTest,
    operation: ModuleOperation,
    site_in: AnsweredSite,
): ValueId! {
    const hir = lowering.file.hir;
    const id = switch (hir.exprAt(call).kind) { .Call c => c, else => unreachable };
    const call_node = hir.callAt(id);
    let callee = lowering.lower_callee(call_node.callee, chain_exit, null);
    if (call_node.is_chain_start()) {
        callee.function = lowering.branch_if_expression_nullish(call_node.callee, callee.function, chain_exit.?);
    }

    let values = std.array_list.Managed(ValueId).init(allocator);
    defer values.deinit();
    if (site_in.form == .ArmReadByTranspiler) {
        const arg_count = call_node.args.len;
        std.debug.assert(arg_count > 0);
        const first_val = lowerNameAsTranspilerPrintsIt(
            lowering,
            hir.id_at(call_node.args, 0),
            operation != .RequireResolve,
        );
        values.append(first_val)?;
        let idx: usize = 1;
        while (idx < arg_count) : (idx += 1) {
            values.append(lowering.lower_expression(hir.id_at(call_node.args, idx)))?;
        }
    } else {
        const lowered_args = lowering.lower_arguments_values(call_node.args);
        values.appendSlice(lowered_args)?;
    }

    lowering.set_position(lowering.file.load_position(call));
    didLowerCalleeOfSite(lowering, callee.function);
    let other_callee = callee;

    let condition = lowering.builder.boolean(false);
    switch (test_kind) {
        .Expected expected => {
            if (expected == BuiltinId.ModuleRequire) {
                condition = emitTestOfOwnRequire(lowering, callee.function);
            } else {
                const exp_val = emitExpectedCallee(lowering, expected);
                condition = lowering.builder.strict_eq(callee.function, exp_val);
            }
        },
        .IsFilled => {
            const empty = lowering.builder.@"undefined"();
            other_callee.function = empty;
            condition = lowering.builder.strict_eq(callee.function, empty);
        },
        .IsTruthy, .IsRequireOf => {
            condition = emitTestOfValue(lowering, callee.function, test_kind).?;
        },
        .Method m => {
            let recv_test: CalleeTest = .IsFilled;
            switch (m.of_receiver.kind) {
                .IsRequireOf => recv_test = CalleeTest{ IsRequireOf: m.of_receiver.exporter },
                .IsTruthy => recv_test = .IsTruthy,
                .IsFilled => recv_test = .IsFilled,
            }
            condition = emitTestOfMethod(lowering, callee, m.expected, m.own_require_kind, recv_test);
        },
        .IsMadeIn file_id => {
            const kept = VariableKey{ RequiresMadeForOwnFile: file_id };
            condition = emitTestOfSetOfRequires(lowering, kept, callee.function);
        },
        .IsMadeForPathIn file_id => {
            const kept = VariableKey{ RequiresMadeForPaths: file_id };
            condition = emitTestOfSetOfRequires(lowering, kept, callee.function);
        },
    }

    const result = lowering.builder.create_variable(null);
    const matched = lowering.create_block();
    const other = lowering.create_block();
    const done = lowering.create_block();

    switch (test_kind) {
        .Expected expected => {
            if (expected == BuiltinId.ModuleRequire && lowering.file.keeps_requires_of_runs()) {
                lowering.builder.branch_blocks(condition, matched, other);
            } else {
                other_callee.function = lowering.builder.add_edge_result(other);
                other_callee.key = null;
                lowering.builder.branch_with_other_proof(condition, matched, other);
            }
        },
        .IsFilled => lowering.builder.branch_blocks(condition, other, matched),
        .IsTruthy, .IsRequireOf, .Method, .IsMadeIn, .IsMadeForPathIn => {
            lowering.builder.branch_blocks(condition, matched, other);
        },
    }

    lowering.continue_in(matched);
    if (maker := site_in.maker_of_asked_require) {
        const is_method_test = switch (test_kind) { .Method => true, else => false };
        const is_method = is_method_test || operation == .RequireResolve;
        let req_val = callee.function;
        if (is_method) {
            if (recv := callee.receiver) req_val = recv;
        }
        const noted = VariableKey{ RequiresMadeForOtherFolders: maker };
        const is_noted = emitTestOfSetOfRequires(lowering, noted, req_val);
        const made_for_own_folder = lowering.create_block();
        lowering.builder.branch_blocks(is_noted, other, made_for_own_folder);
        lowering.continue_in(made_for_own_folder);
    }

    let is_other_arm_read = true;
    let specifier: ValueId? = if (values.items.len > 0) values.items[0] else null;
    switch (test_kind) {
        .Expected, .IsRequireOf, .IsMadeIn, .IsMadeForPathIn => {
            is_other_arm_read = true;
        },
        .IsFilled, .IsTruthy => {
            is_other_arm_read = false;
        },
        .Method m => {
            is_other_arm_read = true;
            switch (m.form) {
                .Direct => unreachable,
                .Call => specifier = if (values.items.len > 1) values.items[1] else null,
                .Apply => {
                    if (site_in.answer_kind == ANSWER_COMPUTED) {
                        const first_idx = lowering.builder.integer(0);
                        specifier = lowering.builder.elem_get(values.items[1], first_idx);
                    } else {
                        specifier = null;
                    }
                },
            }
        },
    }

    const site = site_in.inOneArm(is_other_arm_read);
    const loaded = emitOperation(allocator, lowering, operation, site, specifier)?;
    lowering.builder.write_variable(result, loaded);
    lowering.jump(done);

    lowering.continue_in(other);
    const returned = lowering.emit_call_expression_values(call, other_callee, values.items, false);
    lowering.builder.write_variable(result, returned);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

/// If `module` is a runtime module whose namespace can be replaced by a builtin object, return that `BuiltinId`.
pub fn findObjectReplacingNamespace(hir: auto, decisions: auto, arguments: auto, module: auto): BuiltinId? {
    if (arguments.len == 0) return null;
    const first = hir.skip_type_assertions(hir.id_at(arguments, 0));
    if (!decisions.is_constant_under_minify_syntax(hir, first)) return null;
    return hir.object_replacing_namespace_for(module);
}

/// Walk up to 8 initializer hops to check whether `made` comes from a call to an imported `createRequire`.
pub fn isMadeByImportedName(hir: auto, bound: auto, made_raw: ExprId): bool {
    let made = hir.skip_type_assertions(made_raw);
    let step: usize = 0;
    while (step < 8) : (step += 1) {
        switch (hir.exprAt(made).kind) {
            .Call call_id => {
                const maker = hir.skip_type_assertions(hir.callAt(call_id).callee);
                const is_ident = switch (hir.exprAt(maker).kind) { .Ident => true, else => false };
                if (!is_ident) return false;
                return bound.is_single_import_spec_binding(maker);
            },
            .Ident => {
                const init_opt = bound.symbol_expression_initializer(hir, made);
                if (init_opt == null) return false;
                made = hir.skip_type_assertions(init_opt.?);
            },
            else => return false,
        }
    }
    return false;
}

/// True when `argument` references a library module discovered via imported loaders.
pub fn namesLibraryModule(file_ctx: auto, files: auto, file_id: FileId, argument: ExprId): bool {
    file_ctx.resolve_loads_through_imported_loaders(files, file_id);
    return file_ctx.named_modules_for_expr(files, file_id, argument).len > 0;
}

/// True when any argument in `arguments` is a spread expression (`...x`).
pub fn hasSpreadArgument(hir: auto, arguments: auto): bool {
    let idx: usize = 0;
    while (idx < arguments.len) : (idx += 1) {
        const is_spread = switch (hir.exprAt(hir.id_at(arguments, idx)).kind) {
            .Spread => true,
            else => false,
        };
        if (is_spread) return true;
    }
    return false;
}
