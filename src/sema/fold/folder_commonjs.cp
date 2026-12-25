// Source: bun-v1.5.0 src/sema/fold/folder_commonjs.rs | Eco: standalone
//! CommonJS loader-name (`module`, `exports`, `require`, `__filename`, `__dirname`) and `this` folding.

pub type Atom = u32;
pub type ExprId = u32;

pub const VARIABLE_COUNT: usize = 5;
pub const KNOWN_OBJECT: Atom = 1;
pub const KNOWN_FUNCTION: Atom = 2;
pub const KNOWN_STRING: Atom = 3;

pub enum CommonJsVariable: u8 { Module = 0, Exports = 1, Require = 2, Filename = 3, Dirname = 4 }
pub enum EsmSyntax: u8 { None, Import, Export }
pub enum Effects: u8 { None = 0, MemberRead = 1, Call = 2, Unknown = 3 }
pub enum Folded: u8 { Unknown = 0, Known = 1 }

pub struct LoaderNames {
    esm_syntax: EsmSyntax = .None,
    is_stored: [5]bool = [ false, false, false, false, false ],
    is_stored_out_of_sight: bool = false,

    static fn of(
        esm_syntax: EsmSyntax,
        unbound_cjs_stores: []const CommonJsVariable,
        names_mapped_arguments: bool,
        has_eval_scopes: bool,
    ): LoaderNames {
        let stored: [5]bool = [ false, false, false, false, false ];
        for (v of unbound_cjs_stores) {
            stored[@intFromEnum(v)] = true;
        }
        return LoaderNames{
            esm_syntax: esm_syntax,
            is_stored: stored,
            is_stored_out_of_sight: names_mapped_arguments || has_eval_scopes,
        };
    }
}

pub fn typeOf(variable: CommonJsVariable): Atom {
    return switch (variable) {
        .Module, .Exports => KNOWN_OBJECT,
        .Require => KNOWN_FUNCTION,
        .Filename, .Dirname => KNOWN_STRING,
    };
}

pub struct OptCjsVar { found: bool = false, variable: CommonJsVariable = .Module }
pub const ComputeLoaderNamesFn = *const fn (*const void!) LoaderNames;
pub const BindingCjsFn = *const fn (*const void!, ExprId) OptCjsVar;
pub const IsFreeCjsFn = *const fn (*const void!, ExprId, CommonJsVariable) bool;
pub const IsReplacedFn = *const fn (*const void!, ExprId) bool;
pub const IsThisOfFileFn = *const fn (*const void!, ExprId) bool;
pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const MarkFoldedFn = *const fn (*!?, ExprId) void;

pub struct CommonJsFolder {
    ctx: *const void!,
    mut_ctx: *!? = null,
    cached_loader_names: LoaderNames? = null,
    conditions: []u8 = [],
    effects: []Effects = [],
    compute_loader_names: ComputeLoaderNamesFn,
    binding_cjs: BindingCjsFn,
    is_free_cjs: IsFreeCjsFn,
    is_replaced_fn: IsReplacedFn,
    is_this_of_file: IsThisOfFileFn,
    skip_type_assertions: SkipTypeAssertFn,
    mark_folded_by_build_alone: MarkFoldedFn,

    fn loaderNames(*_): LoaderNames {
        if (names := _.cached_loader_names) return names;
        const computed = _.compute_loader_names(_.ctx);
        _.cached_loader_names = computed;
        return computed;
    }

    fn isReplacedByDefine(e: ExprId): bool {
        return _.is_replaced_fn(_.ctx, e);
    }

    fn findLoaderName(*_, e: ExprId): CommonJsVariable? {
        const res = _.binding_cjs(_.ctx, e);
        if (!res.found) return null;
        const variable = res.variable;
        if (!_.is_free_cjs(_.ctx, e, variable) || _.isReplacedByDefine(e)) return null;
        const names = _.loaderNames();
        const is_cjs_alone = variable == .Module || variable == .Exports;
        const unchanged = !names.is_stored[@intFromEnum(variable)]
            && !names.is_stored_out_of_sight
            && !(is_cjs_alone && names.esm_syntax != .None);
        return if (unchanged) variable else null;
    }

    fn isThisOfCommonjsFile(*_, e: ExprId): bool {
        if (_.loaderNames().esm_syntax != .None) return false;
        return _.is_this_of_file(_.ctx, e);
    }

    fn noteLoaderValue(*_, e: ExprId): Folded {
        _.conditions[e] = 2;
        _.effects[e] = .None;
        _.mark_folded_by_build_alone(_.mut_ctx, e);
        return .Unknown;
    }

    fn foldLoaderName(*_, e: ExprId): Folded {
        if (_.findLoaderName(e) != null) return _.noteLoaderValue(e);
        return .Unknown;
    }

    fn foldThis(*_, e: ExprId): Folded {
        if (_.isThisOfCommonjsFile(e)) return _.noteLoaderValue(e);
        return .Unknown;
    }

    fn findTypeOfLoaderValue(*_, operand: ExprId): Atom? {
        const unwrapped = _.skip_type_assertions(_.ctx, operand);
        if (_.isThisOfCommonjsFile(unwrapped)) return KNOWN_OBJECT;
        if (v := _.findLoaderName(unwrapped)) return typeOf(v);
        return null;
    }

    fn isTruthyWithoutEffects(e: ExprId): bool {
        return _.conditions[e] == 2 && @intFromEnum(_.effects[e]) >= @intFromEnum(Effects.MemberRead);
    }

    fn copyLoaderValue(*_, e: ExprId, source: ExprId) {
        if (_.isTruthyWithoutEffects(source)) {
            * = _.noteLoaderValue(e);
            _.effects[e] = _.effects[source];
        }
    }
}
