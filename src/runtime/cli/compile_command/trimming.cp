// Source: bun-v1.5.0 src/runtime/cli/compile_command/trimming.rs | Eco: standalone

//! Standalone executable feature trimming planning and decision logic.

pub type UsedFeaturesHandle = *!?;
pub type OptionRequirementsHandle = *!?;
pub type ExecutableSettingsHandle = *!?;
pub type TrimPlanHandle = *!?;
pub type DecisionHandle = *!?;
pub type FeatureEdgesHandle = *!?;
pub type ZBoxHandle = *!?;
pub type TargetHandle = *!?;
pub type EnvLoaderHandle = *!?;
pub type CompileRequestHandle = *!?;
pub type AotOptionsHandle = *!?;
pub type TrimRequestHandle = *!?;
pub type FailurePayloadHandle = *!?;

/// Standalone module graph flags matching `bun_standalone_graph::StandaloneModuleGraph::Flags`.
pub const FLAG_DISABLE_AUTOLOAD_BUNFIG: u32 = 1 << 0;
pub const FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON: u32 = 1 << 1;
pub const FLAG_DISABLE_AUTOLOAD_TSCONFIG: u32 = 1 << 2;

/// Explain flags matching `bun_options_types::aot_options::ExplainSet`.
pub const EXPLAIN_RUNTIME_USE: u32 = 1 << 0;

/// Runtime feature identifiers matching `bun_options_types::trim::Feature`.
pub const FEATURE_ORDER_RECORDER: u32 = 1;

pub const LABEL_COMPILE_INSPECTOR: string = "--compile-inspector";
pub const LABEL_AOT_RECORD_ORDER: string = "--aot-record-order";

pub enum CompiledOutput: u8 {
    WithRuntime = 0,
    ProgramFile = 1,
}

pub enum CompileProductKind: u8 {
    Executable = 0,
    InPlace = 1,
}

pub enum PlanStatus: u8 {
    OkNone = 0,
    OkPlanned = 1,
    ErrTemplateUnreadable = 2,
    ErrUnsupported = 3,
    ErrTrim = 4,
}

pub enum UnrequestedCutKind: u8 {
    Nothing = 0,
    Planned = 1,
    Unknown = 2,
}

pub enum TrimmingKind: u8 {
    NotAsked = 0,
    Decided = 1,
    Planned = 2,
}

pub err TrimFailure {
    TemplateUnreadable,
    TrimFailed,
    ExecutableNotFound,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct FailureOut {
    kind: u8,
    payload: FailurePayloadHandle,
}

pub @c {
    fn Bun__Trimming__readExecArgvRequirements(argv_ptr: ([*]const u8!)?, argv_len: usize): OptionRequirementsHandle;
    fn Bun__Trimming__requirementsContainsInspector(reqs: OptionRequirementsHandle): bool;
    fn Bun__Trimming__requirementsPushInspector(reqs: OptionRequirementsHandle, label_ptr: ([*]const u8!)?, label_len: usize);
    fn Bun__Trimming__requirementsPushFeature(reqs: OptionRequirementsHandle, feature_id: u32, label_ptr: ([*]const u8!)?, label_len: usize);
    fn Bun__Trimming__dropRequirements(reqs: OptionRequirementsHandle);

    fn Bun__Trimming__settingsNew(
        autoloads_bunfig: bool,
        autoloads_package_json: bool,
        autoloads_tsconfig: bool,
        embeds_source_maps: bool,
        exec_argv_reqs: OptionRequirementsHandle,
    ): ExecutableSettingsHandle;
    fn Bun__Trimming__settingsRequirementsMut(settings: ExecutableSettingsHandle): OptionRequirementsHandle;
    fn Bun__Trimming__dropSettings(settings: ExecutableSettingsHandle);

    fn Bun__Trimming__optionsAdmitsInspector(options: AotOptionsHandle): bool;
    fn Bun__Trimming__optionsRecordsOrder(options: AotOptionsHandle): bool;
    fn Bun__Trimming__optionsCompiledOutput(options: AotOptionsHandle): u8;
    fn Bun__Trimming__optionsExplainBits(options: AotOptionsHandle): u32;
    fn Bun__Trimming__optionsTrimRequest(options: AotOptionsHandle): TrimRequestHandle;

    fn Bun__Trimming__trimRequestIsEnabled(req: TrimRequestHandle): bool;
    fn Bun__Trimming__trimRequestCloneWithRemovesUnused(req: TrimRequestHandle, removes_unused: bool): TrimRequestHandle;
    fn Bun__Trimming__trimRequestDefault(): TrimRequestHandle;
    fn Bun__Trimming__dropTrimRequest(req: TrimRequestHandle);

    fn Bun__Trimming__inputRemovesAnything(
        used: UsedFeaturesHandle,
        settings: ExecutableSettingsHandle,
        req: TrimRequestHandle,
    ): bool;
    fn Bun__Trimming__planWithExecutableImage(
        used: UsedFeaturesHandle,
        settings: ExecutableSettingsHandle,
        req: TrimRequestHandle,
        template: ZBoxHandle,
        out_plan: *TrimPlanHandle!,
        out_err: *FailurePayloadHandle!,
    ): u8;
    fn Bun__Trimming__planSetUnrequestedCut(plan: TrimPlanHandle, cut_kind: u8, unrequested_plan: TrimPlanHandle);
    fn Bun__Trimming__planDecision(plan: TrimPlanHandle): DecisionHandle;
    fn Bun__Trimming__dropPlan(plan: TrimPlanHandle);

    fn Bun__Trimming__readFeatureEdges(template: ZBoxHandle, out_edges: *FeatureEdgesHandle!): bool;
    fn Bun__Trimming__defaultFeatureEdges(): FeatureEdgesHandle;
    fn Bun__Trimming__dropFeatureEdges(edges: FeatureEdgesHandle);
    fn Bun__Trimming__decide(
        used: UsedFeaturesHandle,
        settings: ExecutableSettingsHandle,
        req: TrimRequestHandle,
        edges: FeatureEdgesHandle,
    ): DecisionHandle;
    fn Bun__Trimming__dropDecision(decision: DecisionHandle);

    fn Bun__Trimming__requestOptions(req: CompileRequestHandle): AotOptionsHandle;
    fn Bun__Trimming__requestProductKind(req: CompileRequestHandle): u8;
    fn Bun__Trimming__requestExecutableFlags(req: CompileRequestHandle): u32;
    fn Bun__Trimming__requestExecutableExecArgv(req: CompileRequestHandle): RawSlice;
    fn Bun__Trimming__requestExecutableEmbedsSourceMaps(req: CompileRequestHandle): bool;
    fn Bun__Trimming__requestTargetExecutable(
        req: CompileRequestHandle,
        out_template: *ZBoxHandle!,
        out_err: *FailurePayloadHandle!,
    ): bool;
    fn Bun__Trimming__dropZBox(zbox: ZBoxHandle);
}

/// RAII wrapper for `ExecutableSettings`.
pub struct SettingsGuard {
    handle: ExecutableSettingsHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Trimming__dropSettings(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII wrapper for `ZBox` template executable path.
pub struct TemplateGuard {
    handle: ZBoxHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Trimming__dropZBox(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII wrapper for a cloned or default `TrimRequest`.
pub struct TrimRequestGuard {
    handle: TrimRequestHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Trimming__dropTrimRequest(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII wrapper for `FeatureEdges`.
pub struct FeatureEdgesGuard {
    handle: FeatureEdgesHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Trimming__dropFeatureEdges(_.handle); }
            _.handle = null;
        }
    }
}

/// RAII wrapper for an owned `TrimPlan`.
pub struct TrimPlan {
    handle: TrimPlanHandle = null,

    fn isSome(): bool {
        return _.handle != null;
    }

    fn take(*_): TrimPlanHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Trimming__dropPlan(_.handle); }
            _.handle = null;
        }
    }
}

/// Result of trimming decision: `without_tools` is what every executable leaves out, `--trim` or not.
pub struct Trimming {
    kind: TrimmingKind = TrimmingKind.NotAsked,
    plan_handle: TrimPlanHandle = null,
    without_tools: TrimPlanHandle = null,
    decision_handle: DecisionHandle = null,
    has_edges_flag: bool = true,

    fn plan(): TrimPlanHandle {
        return switch (_.kind) {
            .Planned => _.plan_handle,
            .NotAsked, .Decided => _.without_tools,
        };
    }

    fn decision(): DecisionHandle {
        return switch (_.kind) {
            .NotAsked => null,
            .Decided => _.decision_handle,
            .Planned => if (_.plan_handle != null) unsafe { Bun__Trimming__planDecision(_.plan_handle) } else null,
        };
    }

    fn hasEdges(): bool {
        return switch (_.kind) {
            .Decided => _.has_edges_flag,
            .NotAsked, .Planned => true,
        };
    }

    ~init() {
        if (_.plan_handle != null) {
            unsafe { Bun__Trimming__dropPlan(_.plan_handle); }
            _.plan_handle = null;
        }
        if (_.without_tools != null) {
            unsafe { Bun__Trimming__dropPlan(_.without_tools); }
            _.without_tools = null;
        }
        if (_.decision_handle != null) {
            unsafe { Bun__Trimming__dropDecision(_.decision_handle); }
            _.decision_handle = null;
        }
    }
}

/// Collect runtime requirements implied by embedded `exec_argv`.
pub fn collectExecArgvRequirements(exec_argv: []const u8): OptionRequirementsHandle {
    return unsafe { Bun__Trimming__readExecArgvRequirements(exec_argv.ptr, exec_argv.len) };
}

/// Add build-option requirements (`--compile-inspector` and `--aot-record-order`).
/// An embedded `--inspect` admits the inspector too, and is listed already.
pub fn addBuildOptionRequirements(options: AotOptionsHandle, requirements: OptionRequirementsHandle) {
    const is_listed = unsafe { Bun__Trimming__requirementsContainsInspector(requirements) };
    if (unsafe { Bun__Trimming__optionsAdmitsInspector(options) } && !is_listed) {
        unsafe {
            Bun__Trimming__requirementsPushInspector(
                requirements,
                LABEL_COMPILE_INSPECTOR.ptr,
                LABEL_COMPILE_INSPECTOR.len,
            );
        }
    }
    if (unsafe { Bun__Trimming__optionsRecordsOrder(options) }) {
        unsafe {
            Bun__Trimming__requirementsPushFeature(
                requirements,
                FEATURE_ORDER_RECORDER,
                LABEL_AOT_RECORD_ORDER.ptr,
                LABEL_AOT_RECORD_ORDER.len,
            );
        }
    }
}

/// Build `ExecutableSettings` from standalone graph flags and embedded `exec_argv`.
pub fn trimSettingsOf(
    flags: u32,
    exec_argv: []const u8,
    embeds_source_maps: bool,
): SettingsGuard {
    const reqs = collectExecArgvRequirements(exec_argv);
    const handle = unsafe {
        Bun__Trimming__settingsNew(
            (flags & FLAG_DISABLE_AUTOLOAD_BUNFIG) == 0,
            (flags & FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON) == 0,
            (flags & FLAG_DISABLE_AUTOLOAD_TSCONFIG) == 0,
            embeds_source_maps,
            reqs,
        )
    };
    return SettingsGuard{ handle: handle };
}

/// Plan executable trimming against the template image.
pub fn planTrimming(
    used: UsedFeaturesHandle,
    settings: ExecutableSettingsHandle,
    request: TrimRequestHandle,
    template: ZBoxHandle,
    out_failure: *FailureOut,
): TrimPlan!TrimFailure {
    if (!unsafe { Bun__Trimming__inputRemovesAnything(used, settings, request) }) {
        return TrimPlan{ handle: null };
    }

    let plan_handle: TrimPlanHandle = null;
    let err_payload: FailurePayloadHandle = null;
    const status = unsafe {
        Bun__Trimming__planWithExecutableImage(
            used,
            settings,
            request,
            template,
            &plan_handle,
            &err_payload,
        )
    };

    if (status == @intFromEnum(PlanStatus.OkPlanned)) {
        return TrimPlan{ handle: plan_handle };
    }
    if (status == @intFromEnum(PlanStatus.OkNone)) {
        return TrimPlan{ handle: null };
    }
    if (status == @intFromEnum(PlanStatus.ErrUnsupported) && !unsafe { Bun__Trimming__trimRequestIsEnabled(request) }) {
        // Nobody asked: a Bun that can't be cut is copied whole.
        return TrimPlan{ handle: null };
    }
    out_failure.kind = status;
    out_failure.payload = err_payload;
    if (status == @intFromEnum(PlanStatus.ErrTemplateUnreadable)) {
        return error.TemplateUnreadable;
    }
    return error.TrimFailed;
}

pub struct SettingsAndTemplate {
    settings: SettingsGuard = SettingsGuard{},
    template: TemplateGuard = TemplateGuard{},
}

fn findSettingsAndTemplate(
    request: CompileRequestHandle,
    out_failure: *FailureOut,
): SettingsAndTemplate!TrimFailure {
    const flags = unsafe { Bun__Trimming__requestExecutableFlags(request) };
    const argv_raw = unsafe { Bun__Trimming__requestExecutableExecArgv(request) };
    let argv: []const u8 = "";
    if (argv_raw.len > 0) {
        if (p := argv_raw.ptr) {
            argv = unsafe { p[0..argv_raw.len] };
        }
    }
    const embeds_sm = unsafe { Bun__Trimming__requestExecutableEmbedsSourceMaps(request) };

    const settings = trimSettingsOf(flags, argv, embeds_sm);
    const options = unsafe { Bun__Trimming__requestOptions(request) };
    const reqs_mut = unsafe { Bun__Trimming__settingsRequirementsMut(settings.handle) };
    addBuildOptionRequirements(options, reqs_mut);

    let template_handle: ZBoxHandle = null;
    let err_payload: FailurePayloadHandle = null;
    const ok = unsafe {
        Bun__Trimming__requestTargetExecutable(request, &template_handle, &err_payload)
    };
    if (!ok) {
        out_failure.kind = 5;
        out_failure.payload = err_payload;
        return error.ExecutableNotFound;
    }
    return SettingsAndTemplate{
        settings: settings,
        template: TemplateGuard{ handle: template_handle },
    };
}

/// What the same command line leaves out of the executable without `--trim`.
pub fn planWithoutTrimFlag(
    request: CompileRequestHandle,
    used: UsedFeaturesHandle,
    out_failure: *FailureOut,
): TrimPlan!TrimFailure {
    const options = unsafe { Bun__Trimming__requestOptions(request) };
    const orig_trim = unsafe { Bun__Trimming__optionsTrimRequest(options) };
    const trim = TrimRequestGuard{
        handle: unsafe { Bun__Trimming__trimRequestCloneWithRemovesUnused(orig_trim, false) },
    };
    const found = findSettingsAndTemplate(request, out_failure)?;
    return planTrimming(used, found.settings.handle, trim.handle, found.template.handle, out_failure);
}

/// Compute the full trimming plan or report-only decision for a compile request.
pub fn decideTrimming(
    request: CompileRequestHandle,
    used: UsedFeaturesHandle,
    out_failure: *FailureOut,
): Trimming!TrimFailure {
    const options = unsafe { Bun__Trimming__requestOptions(request) };
    const trim = unsafe { Bun__Trimming__optionsTrimRequest(options) };
    const found = findSettingsAndTemplate(request, out_failure)?;

    const product_kind = unsafe { Bun__Trimming__requestProductKind(request) };
    const compiled_output = unsafe { Bun__Trimming__optionsCompiledOutput(options) };
    let plan = TrimPlan{ handle: null };
    if (product_kind == @intFromEnum(CompileProductKind.Executable) && compiled_output == @intFromEnum(CompiledOutput.WithRuntime)) {
        plan = planTrimming(used, found.settings.handle, trim, found.template.handle, out_failure)?;
    }

    const trim_enabled = unsafe { Bun__Trimming__trimRequestIsEnabled(trim) };
    if (plan.isSome() && trim_enabled) {
        const unreq_cfg = TrimRequestGuard{
            handle: unsafe { Bun__Trimming__trimRequestDefault() },
        };
        let ignored_fail = FailureOut{ kind: 0, payload: null };
        let unreq_err = false;
        let unreq_plan = planTrimming(
            used,
            found.settings.handle,
            unreq_cfg.handle,
            found.template.handle,
            &ignored_fail,
        ) catch {
            unreq_err = true;
            TrimPlan{ handle: null }
        };
        if (unreq_err) {
            unsafe {
                Bun__Trimming__planSetUnrequestedCut(
                    plan.handle,
                    @intFromEnum(UnrequestedCutKind.Unknown),
                    null,
                );
            }
        } else if (unreq_plan.isSome()) {
            const raw_unreq = unreq_plan.take();
            unsafe {
                Bun__Trimming__planSetUnrequestedCut(
                    plan.handle,
                    @intFromEnum(UnrequestedCutKind.Planned),
                    raw_unreq,
                );
            }
        } else {
            unsafe {
                Bun__Trimming__planSetUnrequestedCut(
                    plan.handle,
                    @intFromEnum(UnrequestedCutKind.Nothing),
                    null,
                );
            }
        }
        return Trimming{
            kind: TrimmingKind.Planned,
            plan_handle: plan.take(),
        };
    }

    const explain_bits = unsafe { Bun__Trimming__optionsExplainBits(options) };
    if (trim_enabled || (explain_bits & EXPLAIN_RUNTIME_USE) != 0) {
        return decideWithoutPlan(used, found.settings.handle, trim, found.template.handle, plan.take());
    }
    return Trimming{
        kind: TrimmingKind.NotAsked,
        without_tools: plan.take(),
    };
}

fn decideWithoutPlan(
    used: UsedFeaturesHandle,
    settings: ExecutableSettingsHandle,
    trim: TrimRequestHandle,
    template: ZBoxHandle,
    without_tools: TrimPlanHandle,
): Trimming {
    let edges_handle: FeatureEdgesHandle = null;
    const has_edges = unsafe { Bun__Trimming__readFeatureEdges(template, &edges_handle) };
    if (!has_edges) {
        edges_handle = unsafe { Bun__Trimming__defaultFeatureEdges() };
    }
    const edges = FeatureEdgesGuard{ handle: edges_handle };

    // A report without `--trim` shows what `--trim` would do.
    let owned_req = TrimRequestGuard{ handle: null };
    let effective_req: TrimRequestHandle = trim;
    if (!unsafe { Bun__Trimming__trimRequestIsEnabled(trim) }) {
        owned_req.handle = unsafe { Bun__Trimming__trimRequestCloneWithRemovesUnused(trim, true) };
        effective_req = owned_req.handle;
    }

    const decision = unsafe { Bun__Trimming__decide(used, settings, effective_req, edges.handle) };
    return Trimming{
        kind: TrimmingKind.Decided,
        decision_handle: decision,
        has_edges_flag: has_edges,
        without_tools: without_tools,
    };
}
