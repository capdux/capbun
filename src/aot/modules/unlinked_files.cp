// Source: bun-v1.5.0 src/aot/modules/unlinked_files.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import load_proj from "../load/project.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Platforms = builtins_id.Platforms;
pub const FileId = load_proj.FileId;
pub const Atom = u32;
pub const ExprId = u32;
pub const SymbolId = u32;

pub enum SourceDialect: u8 { Program = 0, Runtime = 1 }
pub enum LanguageMembers: u8 { Held = 0, Released = 1 }
pub struct ImportSiteTarget { kind: u32, target: u32? }
pub union(enum) LinkedBinding { Unknown: void, Builtin: BuiltinId }
pub struct LoadedValueStub { present: bool = false }
pub union(enum) PrototypeOperation { CopyProperties: u32, Other: void }
pub struct NamedValue { id: u32 }

pub struct ResolvedBuiltinsEntry {
    ctx: *!?,
    builtin_of_expr_fn: *const fn (*!?, ExprId): BuiltinId?,
    deinit_fn: (*const fn (*!?))?,
    fn builtinOfExpression(expr: ExprId): BuiltinId? { return _.builtin_of_expr_fn(_.ctx, expr); }
    ~init() { if (df := _.deinit_fn) df(_.ctx); }
}

pub struct BuiltinNamesMap {
    ctx: *!?,
    get_fn: *const fn (*!?, Atom): builtins_table.NameId?,
    deinit_fn: (*const fn (*!?))?,
    fn get(name: Atom): builtins_table.NameId? { return _.get_fn(_.ctx, name); }
    ~init() { if (df := _.deinit_fn) df(_.ctx); }
}

pub struct ResolveInputView {
    file: FileId,
    targets: []const ImportSiteTarget,
    names: *const BuiltinNamesMap,
    platform: Platforms,
    dialect: SourceDialect,
    runs_tests: bool,
    language_members: LanguageMembers,
}

pub struct FilesHostView {
    ctx: *!?,
    module_count: usize,
    compiled_files: []const FileId,
    ran_out_of_stack_fn: *const fn (*!?, FileId): bool,
    import_site_kinds_fn: *const fn (*!?, FileId): []const u32,
    resolve_file_fn: *const fn (*!?, *const ResolveInputView): ResolvedBuiltinsEntry,
    is_dead_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    prototype_op_fn: *const fn (*!?, BuiltinId): PrototypeOperation?,
    static_referent_fn: *const fn (*!?, *const UnlinkedFiles, FileId, ExprId): NamedValue?,
}

fn lessThanTarget(_: void, a: ImportSiteTarget, b: ImportSiteTarget): bool { return a.kind < b.kind; }

pub struct UnlinkedFiles {
    files: FilesHostView,
    builtin_names: BuiltinNamesMap,
    platform: Platforms,
    builtins: std.array_list.Managed(ResolvedBuiltinsEntry?),

    static fn init(
        allocator: std.mem.Allocator,
        files: FilesHostView,
        move builtin_names: BuiltinNamesMap,
        platform: Platforms,
    ): UnlinkedFiles! {
        let builtins = std.array_list.Managed(ResolvedBuiltinsEntry?).init(allocator);
        errdefer {
            for (*slot of builtins.items) { if (slot.* != null) slot.*.?.~init(); }
            builtins.deinit();
        }
        builtins.resize(files.module_count)?;
        for (*slot of builtins.items) slot.* = null;
        let targets = std.array_list.Managed(ImportSiteTarget).init(allocator);
        defer targets.deinit();

        for (file of files.compiled_files) {
            if (files.ran_out_of_stack_fn(files.ctx, file)) continue;
            targets.clearRetainingCapacity();
            const kinds = files.import_site_kinds_fn(files.ctx, file);
            targets.ensureTotalCapacity(kinds.len)?;
            for (k of kinds) targets.appendAssumeCapacity(ImportSiteTarget{ kind: k, target: null });
            const empty_ctx: void = undefined;
            std.mem.sort(ImportSiteTarget, targets.items, empty_ctx, lessThanTarget);
            const resolve_input = ResolveInputView{
                file: file, targets: targets.items, names: &builtin_names,
                platform: platform, dialect: .Program, runs_tests: false, language_members: .Held,
            };
            builtins.items[@as(usize, file)] = files.resolve_file_fn(files.ctx, &resolve_input);
        }
        return UnlinkedFiles{ files: files, builtin_names: move builtin_names, platform: platform, builtins: move builtins };
    }

    fn builtinOfExpression(file: FileId, expr: ExprId): BuiltinId? {
        if (entry := _.builtins.items[@as(usize, file)]) return entry.builtinOfExpression(expr);
        return null;
    }

    fn builtinMember(holder: BuiltinId, name: Atom): BuiltinId? {
        const name_id = _.builtin_names.get(name) ?? return null;
        return switch (builtins_table.member(holder, name_id)) {
            .Found m => if (builtins_table.existsOn(m, _.platform)) builtins_table.canonicalId(m) else null,
            .Unknown, .Absent => null,
        };
    }

    fn linkedBinding(file: FileId, symbol: SymbolId): LinkedBinding { * = file; * = symbol; return LinkedBinding{ Unknown: {} }; }
    fn moduleExport(name: Atom): LinkedBinding { * = name; return LinkedBinding{ Unknown: {} }; }
    fn loadedValue(file: FileId, expr: ExprId): LoadedValueStub? { * = file; * = expr; return null; }
    fn isDeadStore(file: FileId, target: ExprId): bool { return _.files.is_dead_expr_fn(_.files.ctx, file, target); }

    fn findTargetOfCopiedProperties(builtin: BuiltinId): u32? {
        const op = _.files.prototype_op_fn(_.files.ctx, builtin) ?? return null;
        return switch (op) { .CopyProperties target => target, .Other => null };
    }

    fn findNamedValue(file: FileId, expression: ExprId): NamedValue? {
        return _.files.static_referent_fn(_.files.ctx, _, file, expression);
    }

    ~init() {
        for (*slot of _.builtins.items) { if (slot.* != null) slot.*.?.~init(); }
        _.builtins.deinit();
        _.builtin_names.~init();
    }
}
