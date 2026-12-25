// Source: bun-v1.5.0 src/aot/lower/commonjs/variables.rs | Eco: decouple

import builtin from "builtin";
import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const CommonJsParameter = ir_generated.CommonJsParameter;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const VariableId = ir_ids.VariableId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;

pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const StmtId = u32;

pub enum CommonJsVariable {
    Exports,
    Require,
    Module,
    Filename,
    Dirname,
    fn name(): []const u8 {
        return switch (_) {
            .Exports => "exports",
            .Require => "require",
            .Module => "module",
            .Filename => "__filename",
            .Dirname => "__dirname",
        };
    }
}

pub const WRAPPER_PARAMETERS: [5]CommonJsVariable = [
    CommonJsVariable.Exports,
    CommonJsVariable.Require,
    CommonJsVariable.Module,
    CommonJsVariable.Filename,
    CommonJsVariable.Dirname,
];

pub const VARIABLES_OF_ES_MODULE: [3]CommonJsVariable = [
    CommonJsVariable.Require,
    CommonJsVariable.Filename,
    CommonJsVariable.Dirname,
];

pub fn variable_of(parameter: CommonJsParameter): CommonJsVariable {
    return switch (parameter) {
        .Exports => CommonJsVariable.Exports,
        .Require => CommonJsVariable.Require,
        .Module => CommonJsVariable.Module,
        .Filename => CommonJsVariable.Filename,
        .Dirname => CommonJsVariable.Dirname,
    };
}

pub fn wrapper_parameter_index(variable: CommonJsVariable): u32 {
    let idx: usize = 0;
    while (idx < WRAPPER_PARAMETERS.len) : (idx += 1) {
        if (WRAPPER_PARAMETERS[idx] == variable) { return @as(u32, @intCast(idx)); }
    }
    unreachable;
}

pub struct UndeclaredWrapperList {
    items: [5]CommonJsVariable = [
        CommonJsVariable.Exports,
        CommonJsVariable.Exports,
        CommonJsVariable.Exports,
        CommonJsVariable.Exports,
        CommonJsVariable.Exports,
    ],
    len: usize = 0,
    fn slice(): []const CommonJsVariable {
        return _.items[0.._.len];
    }
}

pub fn undeclared_wrapper_parameters(bound: auto): UndeclaredWrapperList {
    const redeclared = bound.runtime.redeclared_commonjs_variables();
    let out = UndeclaredWrapperList{};
    for (variable of WRAPPER_PARAMETERS) {
        let is_redeclared = false;
        for (entry of redeclared) {
            if (entry.variable == variable) {
                is_redeclared = true;
                break;
            }
        }
        if (!is_redeclared) {
            out.items[out.len] = variable;
            out.len += 1;
        }
    }
    return out;
}

/// The names that the wrapped body of a file holds in slots of its own. A name that the text never stores to, and
/// reaches by nothing but the name, is what it is in a file without a wrapper.
pub struct WrapperSlots {
    bits: u8 = 0,
    static fn of(bound: auto, decisions: auto, may_be_reevaluated: bool): WrapperSlots {
        let has_live_eval = false;
        for (entry of bound.runtime.eval_scopes()) {
            if (!decisions.is_dead_expr(entry.call)) {
                has_live_eval = true;
                break;
            }
        }
        let has_with_scope = false;
        for (scope of bound.scopes) {
            switch (scope.kind) {
                .With => {
                    has_with_scope = true;
                    break;
                }
                else => {},
            }
        }
        const holds_all = may_be_reevaluated
            || bound.file_uses_arguments()
            || has_live_eval
            || has_with_scope;
        let slots = WrapperSlots{};
        const stores = bound.runtime.unbound_name_stores();
        for (variable of WRAPPER_PARAMETERS) {
            let stored = false;
            if (!holds_all && variable != CommonJsVariable.Exports) {
                for (store of stores) {
                    if (bound.binding_is_commonjs(store.target, variable)
                        && !decisions.is_dead_expr(store.target))
                    {
                        stored = true;
                        break;
                    }
                }
            }
            if (holds_all || variable == CommonJsVariable.Exports || stored) {
                const shift: u3 = @intCast(wrapper_parameter_index(variable));
                slots.bits |= (@as(u8, 1) << shift);
            }
        }
        return slots;
    }
    fn contains(variable: CommonJsVariable): bool {
        const shift: u3 = @intCast(wrapper_parameter_index(variable));
        return (_.bits & (@as(u8, 1) << shift)) != 0;
    }
}

pub enum BodyForm {
    NotCommonJs,
    Plain,
    Wrapped,
}

pub enum SourcePathUse {
    HasNone,
    Unnamed,
    Named,
}

pub struct CommonJsState {
    form: BodyForm = BodyForm.NotCommonJs,
    keeps_first_exports: bool = false,
    source_path: SourcePathUse = SourcePathUse.HasNone,
    is_seen_by_direct_eval: [3]bool = [ false, false, false ],
}

pub enum VariableSourceKind {
    WrapperParameter,
    MappedWrapperParameter,
    ModuleValue,
    ModuleExports,
    NoObject,
    ImportMetaMember,
    ModuleVariable,
    SourcePath,
    FreeName,
}

pub struct VariableSource {
    kind: VariableSourceKind,
    builtin: BuiltinId = BuiltinId.Object,
    member_name: []const u8 = "",
    static fn plain(kind: VariableSourceKind): VariableSource {
        return VariableSource{ kind: kind };
    }
    static fn moduleValue(builtin: BuiltinId): VariableSource {
        return VariableSource{ kind: .ModuleValue, builtin: builtin };
    }
    static fn importMetaMember(name: []const u8): VariableSource {
        return VariableSource{ kind: .ImportMetaMember, member_name: name };
    }
}

pub struct ByteBuf {
    items: std.array_list.Managed(u8),
    static fn init(allocator: std.mem.Allocator): ByteBuf {
        return ByteBuf{
            items: std.array_list.Managed(u8).init(allocator),
        };
    }
    static fn fromSlice(allocator: std.mem.Allocator, bytes: []const u8): ByteBuf! {
        let buf = ByteBuf.init(allocator);
        buf.items.appendSlice(bytes)?;
        return move buf;
    }
    ~init() { _.items.deinit(); }
}

pub struct ByteBufList {
    entries: std.array_list.Managed(ByteBuf),
    static fn init(allocator: std.mem.Allocator): ByteBufList {
        return ByteBufList{
            entries: std.array_list.Managed(ByteBuf).init(allocator),
        };
    }
    ~init() {
        for (*entry of _.entries.items) { entry.items.deinit(); }
        _.entries.deinit();
    }
}

pub struct JoinedPathItem {
    path: ByteBuf,
    place: usize,
}

pub struct JoinedPathList {
    entries: std.array_list.Managed(JoinedPathItem),
    static fn init(allocator: std.mem.Allocator): JoinedPathList {
        return JoinedPathList{
            entries: std.array_list.Managed(JoinedPathItem).init(allocator),
        };
    }
    ~init() {
        for (*entry of _.entries.items) { entry.path.items.deinit(); }
        _.entries.deinit();
    }
}

pub struct UrlPair {
    first: ByteBuf? = null,
    second: ByteBuf? = null,
    ~init() {
        if (*b := _.first) { b.items.deinit(); }
        if (*b := _.second) { b.items.deinit(); }
    }
}

pub struct WrapperPathResult {
    variable: CommonJsVariable,
    properties: std.array_list.Managed(BuiltinId),
    static fn init(variable: CommonJsVariable, allocator: std.mem.Allocator): WrapperPathResult {
        return WrapperPathResult{
            variable: variable,
            properties: std.array_list.Managed(BuiltinId).init(allocator),
        };
    }
    ~init() { _.properties.deinit(); }
}

pub struct ValueIdList {
    items: std.array_list.Managed(ValueId),
    static fn init(allocator: std.mem.Allocator): ValueIdList {
        return ValueIdList{
            items: std.array_list.Managed(ValueId).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub struct SeenEvalList {
    items: [3]CommonJsVariable = [
        CommonJsVariable.Require,
        CommonJsVariable.Require,
        CommonJsVariable.Require,
    ],
    len: usize = 0,
    fn slice(): []const CommonJsVariable {
        return _.items[0.._.len];
    }
}

pub fn is_commonjs_module(file: auto): bool {
    return switch (file.inputs.modules.kind(file.file)) {
        .CommonJs => true,
        .SourceText, .Data, .RuntimeSource => false,
        .Runtime, .External => unreachable,
    };
}

pub fn compute_state(file: auto, mods: auto): CommonJsState {
    const hir = file.hir;
    const bound = file.bound;
    const has_source = file.inputs.sources.has_source_path(file.file);
    let knows_where_files_lie = false;
    for (entry of hir.texts_of_data_files) {
        if (std.mem.startsWith(u8, file.queries.atom_bytes(entry.path), mods.where_file_lies)) {
            knows_where_files_lie = true;
            break;
        }
    }
    let source_path: SourcePathUse = SourcePathUse.HasNone;
    if (has_source) {
        let names_path_ident = false;
        if (!knows_where_files_lie) {
            for (ib of bound.ident_bindings()) {
                const is_path_cjs = bound.binding_is_commonjs(ib.expr, CommonJsVariable.Filename)
                    || bound.binding_is_commonjs(ib.expr, CommonJsVariable.Dirname);
                if (is_path_cjs && !file.decisions().is_dead_expr(ib.expr)) {
                    names_path_ident = true;
                    break;
                }
            }
        }
        source_path = if (knows_where_files_lie || names_path_ident)
            SourcePathUse.Named
        else
            SourcePathUse.Unnamed;
    }
    if (!is_commonjs_module(file)) {
        let has_direct_eval = false;
        for (ev of bound.runtime.eval_scopes()) {
            if (!file.decisions().is_dead_expr(ev.call)) {
                has_direct_eval = true;
                break;
            }
        }
        let seen_by_eval: [3]bool = [ false, false, false ];
        if (has_direct_eval) {
            let idx: usize = 0;
            while (idx < VARIABLES_OF_ES_MODULE.len) : (idx += 1) {
                const variable = VARIABLES_OF_ES_MODULE[idx];
                for (ib of bound.ident_bindings()) {
                    if (bound.binding_is_commonjs(ib.expr, variable)
                        && !file.decisions().is_dead_expr(ib.expr))
                    {
                        seen_by_eval[idx] = true;
                        break;
                    }
                }
            }
        }
        return CommonJsState{
            form: BodyForm.NotCommonJs,
            keeps_first_exports: false,
            source_path: source_path,
            is_seen_by_direct_eval: seen_by_eval,
        };
    }
    if (file.inputs.modules.may_run_as_original(file.file)
        || keeps_wrapper(hir, bound, file.decisions(), file.builtins, mods))
    {
        const resolved_path: SourcePathUse = if (source_path == SourcePathUse.Unnamed
            && reads_paths_out_of_sight(bound, file.decisions()))
            SourcePathUse.Named
        else
            source_path;
        return CommonJsState{
            form: BodyForm.Wrapped,
            keeps_first_exports: false,
            source_path: resolved_path,
        };
    }
    return CommonJsState{
        form: BodyForm.Plain,
        keeps_first_exports: keeps_first_exports(
            file.file,
            hir,
            bound,
            file.compiled,
            file.inputs.modules,
            file.builtins,
        ),
        source_path: source_path,
    };
}

pub fn body_form(file: auto): BodyForm {
    return file.modules.commonjs.form;
}

/// Where a direct eval may have stored into `require`, a closure of an earlier run compares its callee with what each run was given.
pub fn keeps_requires_of_runs(file: auto): bool {
    if (body_form(file) != BodyForm.Wrapped || !file.inputs.modules.may_be_reevaluated(file.file)) { return false; }
    for (site of file.compiled.analysis.import_sites) {
        switch (site.kind) {
            .Require => return true,
            else => {},
        }
    }
    return false;
}

fn has_values_of_each_run(file: auto): bool {
    return (body_form(file) == BodyForm.Plain || file.inputs.modules.may_run_as_original(file.file))
        && file.inputs.modules.may_be_reevaluated(file.file);
}

/// Without an `arguments` object, the source can reach the wrapper's arguments only by name. The wrapped body then
/// creates those values at its own entry, so `module` and `require` are not passed to any call.
pub fn is_passed_by_wrapper(file: auto, variable: CommonJsVariable): bool {
    return variable == CommonJsVariable.Exports
        || file.scopes.file_arguments_object() != .None
        || file.inputs.modules.may_run_as_original(file.file);
}

fn find_plain_source(file: auto, variable: CommonJsVariable): VariableSource {
    const modules = file.inputs.modules;
    switch (variable) {
        .Exports => {
            const own = modules.makeFileModuleRef(file.file);
            return switch (modules.shape(own)) {
                .Names, .EsModule => VariableSource.plain(.NoObject),
                .Value, .AsToday => if (has_values_of_each_run(file) || file.modules.commonjs.keeps_first_exports)
                    VariableSource.plain(.WrapperParameter)
                else
                    VariableSource.plain(.ModuleExports),
            };
        }
        .Filename, .Dirname => {
            if (has_source_path(file)) { return VariableSource.plain(.SourcePath); }
            return VariableSource.moduleValue(builtin_of(variable));
        }
        .Require, .Module => return VariableSource.moduleValue(builtin_of(variable)),
    }
}

fn find_file_source(file: auto, variable: CommonJsVariable, mods: auto): VariableSource {
    switch (body_form(file)) {
        .Wrapped => {
            return switch (file.scopes.file_arguments_object()) {
                .Mapped => VariableSource.plain(.MappedWrapperParameter),
                .None, .Unmapped => if (file.scopes.wrapper_slots().contains(variable)
                    && is_read_by_name(file, variable, mods))
                    VariableSource.plain(.WrapperParameter)
                else
                    find_plain_source(file, variable),
            };
        }
        .Plain => return find_plain_source(file, variable),
        .NotCommonJs => {},
    }
    switch (variable) {
        .Module, .Exports => return VariableSource.plain(.FreeName),
        .Filename, .Dirname => {
            if (is_stored(file, variable)
                || file.bound.import_meta_may_be_modified()
                || is_seen_by_direct_eval(file, variable))
            { return VariableSource.plain(.ModuleVariable); }
            if (has_source_path(file)) { return VariableSource.plain(.SourcePath); }
        }
        .Require => {
            if (is_stored(file, variable) || is_seen_by_direct_eval(file, variable)) {
                return VariableSource.plain(.ModuleVariable);
            }
            if (file.bound.import_meta_may_be_modified()) { return VariableSource.moduleValue(builtin_of(variable)); }
        }
    }
    if (path := file.builtins.commonjs_variable(variable)) {
        if (path.mutability == .AlwaysLocked) { return VariableSource.moduleValue(path.id); }
    }
    return VariableSource.importMetaMember(import_meta_member_name(variable));
}

/// The scope walk passes over the names in a specifier that the build reads, as in `require(__filename)`.
fn is_read_by_name(file: auto, variable: CommonJsVariable, mods: auto): bool {
    if (variable == CommonJsVariable.Exports) return true;
    const stored = mods.make_commonjs_slot_ref(mods.module.file_scope(file), variable);
    return file.scopes.placement(stored) != null;
}

fn find_path_text(allocator: std.mem.Allocator, file: auto, owner: FileId, builtin: BuiltinId, mods: auto): (ByteBuf?)! {
    const is_commonjs = file.inputs.modules.kind(owner) == .CommonJs;
    const path = file.inputs.sources.public_path(owner);
    const is_commonjs_text = mods.is_name_of_text(path) && is_commonjs;
    return find_text_in_path(allocator, path, is_commonjs_text, builtin);
}

pub fn find_text_made_of_own_path(allocator: std.mem.Allocator, file: auto, start_expr: ExprId, mods: auto): (ByteBuf?)! {
    let right_operands = std.array_list.Managed(ExprId).init(allocator);
    defer right_operands.deinit();
    let expression = start_expr;
    while (true) {
        expression = file.skip_type_syntax(expression);
        switch (file.hir.exprAt(expression).kind) {
            .Binary bin => {
                if (bin.op == .Add) {
                    right_operands.append(bin.right)?;
                    expression = bin.left;
                    continue;
                }
                break;
            }
            else => break,
        }
    }
    let text_opt = find_own_path_operand(allocator, file, expression, mods)?;
    if (text_opt == null) return null;
    let text = move text_opt.?;
    while (right_operands.items.len > 0) {
        const right = right_operands.pop().?;
        let part_opt = find_text_made_of_own_path(allocator, file, right, mods)?;
        if (part_opt == null) return null;
        let part = move part_opt.?;
        text.items.appendSlice(part.items.items)?;
    }
    return move text;
}

fn find_own_path_operand(allocator: std.mem.Allocator, file: auto, expression: ExprId, mods: auto): (ByteBuf?)! {
    const hir = file.hir;
    switch (hir.exprAt(expression).kind) {
        .String text => { return ByteBuf.fromSlice(allocator, file.queries.atom_bytes(text))?; }
        .Dot dot => {
            if (dot.chain != .No) return null;
            const obj_inner = file.skip_type_syntax(dot.obj);
            const is_import_meta = switch (hir.exprAt(obj_inner).kind) {
                .ImportMeta => true,
                else => false,
            };
            const is_as_loaded = is_import_meta
                && !file.bound.import_meta_may_be_modified()
                && file.decisions().is_unknown_constant(hir, expression);
            if (!is_as_loaded) return null;
            let path_opt = find_path_text(allocator, file, file.file, BuiltinId.ImportMetaPath, mods)?;
            if (path_opt == null) return null;
            let path = move path_opt.?;
            if (std.mem.indexOfScalar(u8, path.items.items, '?') != null) { return null; }
            if (dot.name == mods.known.meta_dir || dot.name == mods.known.meta_dirname) {
                return find_path_text(allocator, file, file.file, BuiltinId.ImportMetaDir, mods);
            }
            if (dot.name == mods.known.url) { return mods.write_url_of_path(allocator, path.items.items); }
            if (dot.name == mods.known.path || dot.name == mods.known.meta_filename) { return move path; }
            return null;
        }
        .Template tmpl => {
            const parts = hir.template_parts(expression);
            let text = ByteBuf.init(allocator);
            let part_idx: usize = 0;
            for (substitution of hir.ids(tmpl.exprs)) {
                if (part_idx >= parts.len) return null;
                const cooked_opt = parts[part_idx].cooked;
                if (cooked_opt == null) return null;
                text.items.appendSlice(file.queries.atom_bytes(cooked_opt.?))?;
                part_idx += 1;
                let sub_opt = find_text_made_of_own_path(allocator, file, substitution, mods)?;
                if (sub_opt == null) return null;
                let sub = move sub_opt.?;
                text.items.appendSlice(sub.items.items)?;
            }
            if (part_idx >= parts.len) return null;
            const tail_opt = parts[part_idx].cooked;
            if (tail_opt == null) return null;
            text.items.appendSlice(file.queries.atom_bytes(tail_opt.?))?;
            return move text;
        }
        else => return null,
    }
}

fn has_source_path(file: auto): bool {
    return file.modules.commonjs.source_path != SourcePathUse.HasNone;
}

fn find_source_path_text(allocator: std.mem.Allocator, file: auto, variable: CommonJsVariable, mods: auto): (ByteBuf?)! {
    const is_folder: bool = switch (variable) {
        .Filename => false,
        .Dirname => true,
        .Require, .Module, .Exports => return null,
    };
    if (!has_source_path(file)) return null;
    const path_opt = file.inputs.sources.source_path(file.file);
    if (path_opt == null) return null;
    const path = path_opt.?;
    if (is_folder) { return ByteBuf.fromSlice(allocator, directory_of_source(path))?; }
    let out = ByteBuf.fromSlice(allocator, path)?;
    if (source := mods.parsed_source(file.queries.files(), file.file)) {
        if (with_query := source.file_with_query) { out.items.appendSlice(with_query.query)?; }
    }
    return move out;
}

pub fn find_spellings_of_source_directory(allocator: std.mem.Allocator, file: auto, mods: auto): ByteBufList! {
    let spellings = ByteBufList.init(allocator);
    let text_opt = find_source_path_text_if_named(allocator, file, CommonJsVariable.Dirname, mods)?;
    if (text_opt != null) {
        let text = move text_opt.?;
        const style = mods.path_style_of(file.inputs.options.platform);
        let joined = mods.with_separators_of_host(allocator, text.items.items, style)?;
        const is_other_text = !std.mem.eql(u8, joined.items.items, text.items.items);
        spellings.entries.append(move text)?;
        if (is_other_text) { spellings.entries.append(move joined)?; }
    }
    return move spellings;
}

struct StandsForEntry {
    key: ByteBuf,
    mod_key: u64,
}

struct StandsForMap {
    entries: std.array_list.Managed(StandsForEntry),
    static fn init(allocator: std.mem.Allocator): StandsForMap {
        return StandsForMap{ entries: std.array_list.Managed(StandsForEntry).init(allocator) };
    }
    ~init() {
        for (*entry of _.entries.items) { entry.key.items.deinit(); }
        _.entries.deinit();
    }
    fn findIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].key.items.items, key)) return i;
        }
        return null;
    }
}

pub fn find_paths_joined_out_of_own_directory(
    allocator: std.mem.Allocator,
    file: auto,
    candidates: auto,
    mods: auto,
): JoinedPathList! {
    if (mods.is_name_of_text(file.inputs.sources.public_path(file.file))) { return JoinedPathList.init(allocator); }
    let found = JoinedPathList.init(allocator);
    const style = mods.path_style_of(file.inputs.options.platform);
    let directories = ByteBufList.init(allocator);
    if (dir_text := find_path_text(allocator, file, file.file, BuiltinId.ImportMetaDir, mods)?) {
        directories.entries.append(move dir_text)?;
    }
    let source_dirs = find_spellings_of_source_directory(allocator, file, mods)?;
    for (*sd of source_dirs.entries.items) {
        let copy = ByteBuf.fromSlice(allocator, sd.items.items)?;
        directories.entries.append(move copy)?;
    }
    let stands_for = StandsForMap.init(allocator);
    const AMBIGUOUS: u64 = std.math.maxInt(u64);
    for (candidate of candidates) {
        const spelling = file.queries.atom_bytes(candidate.spelling);
        const mod_key = mods.module_ref_key(candidate.module);
        if (stands_for.findIndex(spelling) == null) {
            let key_buf = ByteBuf.fromSlice(allocator, spelling)?;
            stands_for.entries.append(StandsForEntry{ key: move key_buf, mod_key: mod_key })?;
        }
    }
    for (directory of directories.entries.items) {
        let dir_fwd = mods.with_forward_slashes(allocator, directory.items.items)?;
        let place: usize = 0;
        for (candidate of candidates) {
            const written = file.queries.atom_bytes(candidate.spelling);
            const names_folder = written.len > 0 && mods.is_portable_sep(written[written.len - 1]);
            let joined_opt = mods.resolve_two_paths(allocator, dir_fwd.items.items, written)?;
            if (joined_opt == null) {
                place += 1;
                continue;
            }
            let joined = move joined_opt.?;
            // `./rules/` is the folder. `./rules` is rules.json where that file lies beside it.
            if (names_folder && (joined.items.items.len == 0 || joined.items.items[joined.items.items.len - 1] != '/')) {
                joined.items.append('/')?;
            }
            let host_joined = mods.with_separators_of_host(allocator, joined.items.items, style)?;
            let cut_len_opt: usize? = null;
            for (d of directories.entries.items) {
                if (std.mem.startsWith(u8, host_joined.items.items, d.items.items)) {
                    cut_len_opt = d.items.items.len;
                    break;
                }
            }
            let seen = ByteBuf.init(allocator);
            if (cut_len := cut_len_opt) {
                let rest = mods.with_forward_slashes(allocator, host_joined.items.items[cut_len..])?;
                seen.items.append('.')?;
                seen.items.appendSlice(rest.items.items)?;
            } else { seen.items.appendSlice(host_joined.items.items)?; }
            const mod_key = mods.module_ref_key(candidate.module);
            if (idx := stands_for.findIndex(seen.items.items)) {
                if (stands_for.entries.items[idx].mod_key != mod_key) { stands_for.entries.items[idx].mod_key = AMBIGUOUS; }
            } else {
                let dup_key = ByteBuf.fromSlice(allocator, seen.items.items)?;
                stands_for.entries.append(StandsForEntry{ key: move dup_key, mod_key: mod_key })?;
                found.entries.append(JoinedPathItem{ path: move seen, place: place })?;
            }
            place += 1;
        }
    }
    let filtered = JoinedPathList.init(allocator);
    for (*item of found.entries.items) {
        if (idx := stands_for.findIndex(item.path.items.items)) {
            if (stands_for.entries.items[idx].mod_key != AMBIGUOUS) {
                let kept_path = ByteBuf.fromSlice(allocator, item.path.items.items)?;
                filtered.entries.append(JoinedPathItem{ path: move kept_path, place: item.place })?;
            }
        }
    }
    return move filtered;
}

pub fn has_source_path_of(file: auto, module_ref: auto): bool {
    return switch (module_ref) {
        .File f => file.inputs.sources.has_source_path(f),
        else => false,
    };
}

pub fn find_url_of_source(allocator: std.mem.Allocator, file: auto, module_ref: auto, mods: auto): (ByteBuf?)! {
    const file_id: FileId = switch (module_ref) {
        .File f => f,
        else => return null,
    };
    if (!file.inputs.reads_source_paths) return null;
    const src_opt = file.inputs.sources.source_path(file_id);
    if (src_opt == null) return null;
    return mods.write_url_of_path(allocator, src_opt.?);
}

pub fn find_url_and_name_joined_to_own_url(
    allocator: std.mem.Allocator,
    file: auto,
    spelled: auto,
    form: auto,
    mods: auto,
): UrlPair! {
    const file_id: FileId = switch (spelled.module) {
        .File f => f,
        else => return UrlPair{},
    };
    const name = file.queries.atom_bytes(spelled.spelling);
    const sources = file.inputs.sources;
    let first_url = mods.write_url_of_module(allocator, sources.public_path(file_id))?;
    let second_url: ByteBuf? = if (mods.is_relative_path(name))
        mods.join_to_url_of_module(allocator, sources.public_path(file.file), name)?
    else
        null;
    const style = mods.path_style_of(file.inputs.options.platform);
    let result = UrlPair{};
    result.first = convert_url_for_form(allocator, move first_url, form, style, mods)?;
    result.second = convert_url_for_form(allocator, move second_url, form, style, mods)?;
    return move result;
}

fn convert_url_for_form(
    allocator: std.mem.Allocator,
    move url_opt: ByteBuf?,
    form: auto,
    style: auto,
    mods: auto,
): (ByteBuf?)! {
    if (form == .Path) {
        if (url := url_opt) {
            let file_path_opt = mods.read_file_url(allocator, url.items.items)?;
            if (fp := file_path_opt) { return mods.with_separators_of_host(allocator, fp.items.items, style)?; }
        }
        return null;
    }
    return move url_opt;
}

/// `new URL()` escapes the segments that it is given. Those appended to its text stay as they are.
pub fn find_escaped_urls(
    allocator: std.mem.Allocator,
    file: auto,
    spelled: auto,
    form: auto,
    mods: auto,
): ByteBufList! {
    const name = file.queries.atom_bytes(spelled.spelling);
    const is_file_mod = switch (spelled.module) {
        .File => true,
        else => false,
    };
    if (form == .Path || !is_file_mod || !mods.is_relative_path(name)) { return ByteBufList.init(allocator); }
    let urls = ByteBufList.init(allocator);
    const own_path = file.inputs.sources.public_path(file.file);
    let escaped = ByteBuf.init(allocator);
    escaped.items.ensureTotalCapacity(name.len)?;
    let segment_has_escape = false;
    const hex_chars = "0123456789ABCDEF";
    let idx: usize = 0;
    while (idx < name.len) : (idx += 1) {
        const byte = name[idx];
        if (mods.is_escaped_in_url(byte)) {
            escaped.items.append('%')?;
            escaped.items.append(hex_chars[byte >> 4])?;
            escaped.items.append(hex_chars[byte & 0x0F])?;
            segment_has_escape = true;
        } else { escaped.items.append(byte)?; }
        const rest = name[idx + 1 ..];
        const ends_segment = rest.len == 0 || rest[0] == '/';
        if (ends_segment && segment_has_escape) {
            segment_has_escape = false;
            let combined = ByteBuf.init(allocator);
            combined.items.appendSlice(escaped.items.items)?;
            combined.items.appendSlice(rest)?;
            if (joined := mods.join_to_url_of_module(allocator, own_path, combined.items.items)?) {
                urls.entries.append(move joined)?;
            }
        }
    }
    return move urls;
}

fn find_source_path_text_if_named(
    allocator: std.mem.Allocator,
    file: auto,
    variable: CommonJsVariable,
    mods: auto,
): (ByteBuf?)! {
    return switch (file.modules.commonjs.source_path) {
        .Named => find_source_path_text(allocator, file, variable, mods),
        .HasNone, .Unnamed => null,
    };
}

pub fn names_source_path(file: auto, expression: ExprId): bool {
    if (!has_source_path(file) || !file.hir.isIdent(expression)) { return false; }
    return file.bound.binding_is_commonjs(expression, CommonJsVariable.Filename)
        || file.bound.binding_is_commonjs(expression, CommonJsVariable.Dirname);
}

pub fn find_wrapper_path(
    allocator: std.mem.Allocator,
    builtins: auto,
    builtin: BuiltinId,
    mods: auto,
): (WrapperPathResult?)! {
    let properties = std.array_list.Managed(BuiltinId).init(allocator);
    defer properties.deinit();
    let entry = builtin;
    while (true) {
        for (variable of WRAPPER_PARAMETERS) {
            if (path := builtins.commonjs_variable(variable)) {
                if (path.id == entry) {
                    let out = WrapperPathResult.init(variable, allocator);
                    out.properties.appendSlice(properties.items)?;
                    return move out;
                }
            }
        }
        properties.append(entry)?;
        if (holder := mods.table.entry(entry).holder) {
            entry = holder;
        } else { return null; }
    }
}

pub fn directory_of_source(path: []const u8): []const u8 {
    const separator: u8 = if (builtin.os.tag == .windows) '\\' else '/';
    const first = std.mem.indexOfScalar(u8, path, separator);
    if (last := std.mem.lastIndexOfScalar(u8, path, separator)) {
        if (first != null && first.? == last) { return path[0 .. last + 1]; }
        return path[0..last];
    }
    return "";
}

pub fn find_text_in_path(
    allocator: std.mem.Allocator,
    path: []const u8,
    is_commonjs_text: bool,
    builtin_val: BuiltinId,
): (ByteBuf?)! {
    let separator: u8 = 0;
    if (is_commonjs_text) {
        separator = '/';
    } else if (path.len >= 1 && path[0] == '/' && std.mem.indexOfScalar(u8, path, '\\') == null) {
        separator = '/';
    } else if (path.len >= 3
        && std.ascii.isAlphabetic(path[0])
        && path[1] == ':'
        && path[2] == '\\'
        && std.mem.indexOfScalar(u8, path, '/') == null)
    {
        separator = '\\';
    } else { return null; }
    switch (builtin_val) {
        .ImportMetaPath => return ByteBuf.fromSlice(allocator, path)?,
        .ImportMetaDir => {
            const end_opt = std.mem.lastIndexOfScalar(u8, path, separator);
            if (separator == '\\' && end_opt != null && end_opt.? == 2) { return null; }
            let end: usize = 0;
            if (e := end_opt) {
                end = e;
            } else if (is_commonjs_text) {
                end = 0;
            } else { return null; }
            return ByteBuf.fromSlice(allocator, path[0..end])?;
        }
        else => return null,
    }
}

fn reads_paths_out_of_sight(bound: auto, decisions: auto): bool {
    if (bound.file_uses_arguments()) return true;
    for (entry of bound.runtime.redeclared_commonjs_variables()) {
        if (entry.variable == CommonJsVariable.Filename || entry.variable == CommonJsVariable.Dirname) { return true; }
    }
    for (ev of bound.runtime.eval_scopes()) { if (!decisions.is_dead_expr(ev.call)) return true; }
    for (scope of bound.scopes) {
        switch (scope.kind) {
            .With => return true,
            else => {},
        }
    }
    return false;
}

fn may_replace_exports(hir: auto, bound: auto, builtins: auto, module_name: ExprId): bool {
    const access: ExprId = switch (bound.parent_of_expr(module_name)) {
        .Expr a => a,
        else => return true,
    };
    const pair_opt = hir.member_key(access);
    if (pair_opt == null || pair_opt.?.object != module_name) { return true; }
    if (resolved := builtins.of_expr(access)) {
        switch (resolved) {
            .Builtin path => {
                if (path.id == BuiltinId.ModuleObjectExports) {
                    const written = bound.outermost_type_assertion(hir, access);
                    let is_deleted = false;
                    switch (bound.parent_of_expr(written)) {
                        .Expr user => {
                            switch (hir.exprAt(user).kind) {
                                .Unary un => { is_deleted = un.op == .Delete; }
                                else => {},
                            }
                        }
                        else => {},
                    }
                    return is_deleted || bound.is_stored_to(hir, access);
                }
                return false;
            }
            .DynamicGlobal, .Intrinsic => return true,
        }
    }
    return true;
}

fn find_enclosing_function(hir: auto, bound: auto, function: FnId): FnId? {
    let next = bound.fn_scope(function);
    while (scope := next) {
        switch (bound.code_unit(scope)) {
            .Function enclosing => { if (enclosing != function) return enclosing; }
            .File => return null,
            else => return null,
        }
        next = bound.runtime_parent_scope(hir, scope);
    }
    return null;
}

pub fn runs_within_file_body(hir: auto, bound: auto, key: FunctionKey): bool {
    let current_fn: FnId? = switch (key) {
        .ModuleBody => null,
        .Source source => source.function,
        else => return false,
    };
    while (function := current_fn) {
        if (hir.fnAt(function).is_async_or_generator()
            || !bound.is_called_only_where_written(hir, function))
        { return false; }
        current_fn = find_enclosing_function(hir, bound, function);
    }
    return true;
}

pub fn keeps_first_exports(
    file_id: FileId,
    hir: auto,
    bound: auto,
    compiled: auto,
    modules: auto,
    builtins: auto,
): bool {
    const own_module = modules.makeFileModuleRef(file_id);
    let has_export_assign = false;
    for (stmt of hir.ids(hir.body)) {
        switch (hir.stmtAt(stmt).kind) {
            .ExportAssign => {
                has_export_assign = true;
                break;
            }
            else => {},
        }
    }
    let replaces_exports = modules.keeps_module_object(own_module)
        || modules.may_be_mocked(own_module)
        || modules.may_be_evicted(own_module)
        || has_export_assign
        || bound.has_export_assignments_in_namespaces(hir);
    let names_exports = false;
    const analysis = compiled.analysis;
    for (binding of analysis.bindings_read_without_expression(hir, bound)) {
        switch (binding) {
            .CommonJs v => {
                if (v == CommonJsVariable.Exports) names_exports = true;
                if (v == CommonJsVariable.Module) replaces_exports = true;
            }
            else => {},
        }
    }
    for (ib of bound.ident_bindings()) {
        if (analysis.decisions.is_dead_expr(ib.expr)) continue;
        switch (ib.binding) {
            .CommonJs v => {
                if (v == CommonJsVariable.Exports) {
                    names_exports = true;
                } else if (v == CommonJsVariable.Module) {
                    if (may_replace_exports(hir, bound, builtins, ib.expr)) { replaces_exports = true; }
                }
            }
            else => {},
        }
    }
    return replaces_exports && names_exports && !modules.may_be_reevaluated(file_id);
}

pub fn keeps_wrapper(hir: auto, bound: auto, decisions: auto, builtins: auto, mods: auto): bool {
    if (bound.file_uses_arguments() || mods.redeclares_what_wrapper_hands_in(hir, bound)) { return true; }
    for (ev of bound.runtime.eval_scopes()) { if (!decisions.is_dead_expr(ev.call)) return true; }
    for (scope of bound.scopes) {
        switch (scope.kind) {
            .With => return true,
            else => {},
        }
    }
    for (store of bound.runtime.unbound_name_stores()) {
        if (decisions.is_dead_expr(store.target)) continue;
        switch (bound.binding(store.target)) {
            .CommonJs v => {
                if (v == CommonJsVariable.Exports) {
                    if (!builtins.is_stored_with_module_exports(store.target)) return true;
                } else { return true; }
            }
            else => {},
        }
    }
    return false;
}

pub fn prepare(file: auto, mods: auto) {
    file.modules.commonjs = compute_state(file, mods);
    if (file.modules.commonjs.source_path == SourcePathUse.Named) {
        file.modules.path_comparisons = file.find_path_comparisons();
    }
}

pub fn builtin_of(variable: CommonJsVariable): BuiltinId {
    return switch (variable) {
        .Require => BuiltinId.ModuleRequire,
        .Module => BuiltinId.ModuleObject,
        .Exports => BuiltinId.ModuleObjectExports,
        .Filename => BuiltinId.ImportMetaPath,
        .Dirname => BuiltinId.ImportMetaDir,
    };
}

fn is_stored(file: auto, variable: CommonJsVariable): bool {
    for (store of file.bound.runtime.unbound_name_stores()) {
        if (file.bound.binding_is_commonjs(store.target, variable)
            && !file.decisions().is_dead_expr(store.target))
        { return true; }
    }
    return false;
}

fn is_seen_by_direct_eval(file: auto, variable: CommonJsVariable): bool {
    const list = variables_seen_by_direct_eval(file);
    for (seen of list.slice()) { if (seen == variable) return true; }
    return false;
}

pub fn variables_seen_by_direct_eval(file: auto): SeenEvalList {
    const flags = file.modules.commonjs.is_seen_by_direct_eval;
    let out = SeenEvalList{};
    let idx: usize = 0;
    while (idx < VARIABLES_OF_ES_MODULE.len) : (idx += 1) {
        if (flags[idx]) {
            out.items[out.len] = VARIABLES_OF_ES_MODULE[idx];
            out.len += 1;
        }
    }
    return out;
}

pub fn path_variable_key(file: auto, variable: CommonJsVariable): VariableKey {
    return VariableKey.makeModulePath(file.file, @intFromEnum(variable));
}

fn ensure_path_variable(file: auto, variable: CommonJsVariable): VariableId {
    return file.ensure_variable(path_variable_key(file, variable));
}

fn import_meta_member_name(variable: CommonJsVariable): []const u8 {
    return switch (variable) {
        .Require => "require",
        .Filename => "path",
        .Dirname => "dir",
        .Module, .Exports => unreachable,
    };
}

fn make_text_key(file: auto, text: []const u8): PropertyKeyId {
    const interned = file.intern_bytes(text);
    return file.text_key(interned);
}

fn emit_value_of_module(allocator: std.mem.Allocator, lowering: auto, owner: FileId, builtin_val: BuiltinId, mods: auto): ValueId! {
    if (text := find_path_text(allocator, lowering.file, owner, builtin_val, mods)?) {
        return lowering.emit_text(text.items.items);
    }
    const mod_ref = lowering.file.inputs.modules.makeFileModuleRef(owner);
    const mod_id = lowering.file.fragment.declare_module(mod_ref);
    const member: []const u8 = switch (builtin_val) {
        .ImportMetaPath => "path",
        .ImportMetaDir => "dir",
        else => return lowering.builder.module_builtin(builtin_val, mod_id),
    };
    const meta = lowering.builder.module_builtin(BuiltinId.ImportMeta, mod_id);
    const key = make_text_key(lowering.file, member);
    return lowering.emit_get(meta, mods.make_constant_property_name(key));
}

pub fn try_lower_module_field(allocator: std.mem.Allocator, lowering: auto, access: ExprId, mods: auto): (ValueId?)! {
    const file = lowering.file;
    const mention_opt = file.builtins.module_object_mention(access);
    if (mention_opt == null) return null;
    const mention = mention_opt.?;
    const field = switch (mention.object_use) {
        .Field f => f,
        else => return null,
    };
    const sources = file.inputs.sources;
    const modules = file.inputs.modules;
    const main = modules.find_commonjs_main(sources.entry_points());
    let owner: FileId = 0;
    switch (mention.owner) {
        .OwnFile => {
            if (body_form(file) != BodyForm.Plain) return null;
            owner = file.file;
        }
        .EntryPoint => {
            if (m := main) {
                owner = m;
            } else { return null; }
        }
        .Related => return null,
    }
    if (modules.keeps_module_object(modules.makeFileModuleRef(owner))) { return null; }
    const location: BuiltinId = switch (field) {
        .Loaded => return lowering.builder.boolean(true),
        .Id => blk: {
            if (main == null) return null;
            if (main.? == owner) return lowering.emit_text(".");
            break :blk BuiltinId.ImportMetaPath;
        },
        .Filename => BuiltinId.ImportMetaPath,
        .Path => BuiltinId.ImportMetaDir,
    };
    return emit_value_of_module(allocator, lowering, owner, location, mods)?;
}

pub fn find_exports_type(lowering: auto, file_id: FileId): TypeId? {
    if (layout := lowering.file.module_exports_layout(file_id)) {
        return lowering.file.fragment.types.intern_layout(layout);
    }
    return null;
}

fn expect_module_value(lowering: auto, builtin_val: BuiltinId, value: ValueId): ValueId {
    if (builtin_val == BuiltinId.ModuleObjectExports) {
        if (expected := find_exports_type(lowering, lowering.file.file)) { return lowering.expect_type(value, expected); }
    }
    return lowering.expect_builtin(value, builtin_val);
}

pub fn expect_variable(lowering: auto, variable: CommonJsVariable, value: ValueId): ValueId {
    if (variable == CommonJsVariable.Exports) {
        if (expected := find_exports_type(lowering, lowering.file.file)) { return lowering.expect_type(value, expected); }
    }
    if (path := lowering.file.builtins.commonjs_variable(variable)) {
        switch (path.mutability) {
            .AlwaysLocked, .ConstantUnlessWritten => { return lowering.expect_builtin(value, path.id); }
            .ChangesOnItsOwn => return value,
        }
    }
    return value;
}

pub fn get_commonjs_variable(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, mods: auto): ValueId! {
    return get_variable(allocator, lowering, variable, false, mods);
}

pub fn get_commonjs_variable_for_typeof(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, mods: auto): ValueId! {
    return get_variable(allocator, lowering, variable, true, mods);
}

pub fn is_function_of_file_that_runs_again(lowering: auto): bool {
    return has_values_of_each_run(lowering.file)
        && !runs_within_file_body(lowering.file.hir, lowering.file.bound, lowering.key);
}

pub fn find_requirer_object(allocator: std.mem.Allocator, lowering: auto, mods: auto): (ValueId?)! {
    if (cr := lowering.created_require_of_site) {
        switch (cr) {
            .Variable req => return lowering.lower_expression(req),
            .Value req => return req,
            .Callee => {},
        }
    }
    const stored = mods.make_commonjs_slot_ref(mods.module.file_scope(lowering.file), CommonJsVariable.Module);
    if (is_function_of_file_that_runs_again(lowering) && lowering.reaches_stored(stored)) {
        return get_commonjs_variable(allocator, lowering, CommonJsVariable.Module, mods)?;
    }
    return null;
}

pub fn find_require_of_run(allocator: std.mem.Allocator, lowering: auto, mods: auto): (ValueId?)! {
    const variable = CommonJsVariable.Require;
    const stored = mods.make_commonjs_slot_ref(mods.module.file_scope(lowering.file), variable);
    if (is_function_of_file_that_runs_again(lowering)
        && body_form(lowering.file) == BodyForm.Plain
        && !is_stored(lowering.file, variable)
        && lowering.reaches_stored(stored))
    { return get_commonjs_variable(allocator, lowering, variable, mods)?; }
    return null;
}

fn find_lowering_source(lowering: auto, variable: CommonJsVariable, mods: auto): VariableSource {
    switch (variable) {
        .Module, .Require => {
            if (is_function_of_file_that_runs_again(lowering) && body_form(lowering.file) == BodyForm.Plain) {
                return VariableSource.plain(.WrapperParameter);
            }
        }
        .Filename, .Dirname => {
            const stored = mods.make_commonjs_slot_ref(mods.module.file_scope(lowering.file), variable);
            const src = find_file_source(lowering.file, variable, mods);
            // A computed path may begin at a directory that the function doesn't name.
            if (src.kind == .WrapperParameter && !lowering.reaches_stored(stored)) {
                return find_plain_source(lowering.file, variable);
            }
            return src;
        }
        .Exports => {},
    }
    return find_file_source(lowering.file, variable, mods);
}

fn get_variable(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, is_for_type_of: bool, mods: auto): ValueId! {
    const src = find_lowering_source(lowering, variable, mods);
    let value: ValueId = undefined;
    switch (src.kind) {
        .WrapperParameter => {
            const scope = mods.module.file_scope(lowering.file);
            value = lowering.get_commonjs_slot(scope, variable);
        }
        .MappedWrapperParameter => {
            const index = wrapper_parameter_index(variable);
            value = lowering.get_file_mapped_argument(index);
        }
        .ModuleValue => { return emit_value_of_module(allocator, lowering, lowering.file.file, src.builtin, mods); }
        .ModuleExports => { value = mods.exports.get_own_exports(lowering); }
        .NoObject => return lowering.builder.boolean(true),
        .ImportMetaMember => {
            const meta = emit_value_of_module(allocator, lowering, lowering.file.file, BuiltinId.ImportMeta, mods)?;
            const key = make_text_key(lowering.file, src.member_name);
            value = lowering.emit_get(meta, mods.make_constant_property_name(key));
        }
        .ModuleVariable => {
            const v_id = ensure_path_variable(lowering.file, variable);
            return lowering.builder.get_module_variable(v_id);
        }
        .SourcePath => { return emit_path_of_own_file(allocator, lowering, variable, mods); }
        .FreeName => { return lowering.emit_free_name_get(variable.name(), is_for_type_of); }
    }
    return expect_variable(lowering, variable, value);
}

pub fn set_commonjs_variable(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, value: ValueId, mods: auto)! {
    const src = find_lowering_source(lowering, variable, mods);
    switch (src.kind) {
        .WrapperParameter => {
            const scope = mods.module.file_scope(lowering.file);
            lowering.set_commonjs_slot(scope, variable, value);
        }
        .MappedWrapperParameter => {
            const index = wrapper_parameter_index(variable);
            lowering.set_file_mapped_argument(index, value);
        }
        .SourcePath => unreachable,
        .ModuleValue, .ImportMetaMember => {
            std.debug.assert(!is_commonjs_module(lowering.file));
            const meta = emit_value_of_module(allocator, lowering, lowering.file.file, BuiltinId.ImportMeta, mods)?;
            const key = make_text_key(lowering.file, import_meta_member_name(variable));
            lowering.emit_set(meta, mods.make_constant_property_name(key), value);
        }
        .ModuleExports, .NoObject => {},
        .ModuleVariable => {
            const v_id = ensure_path_variable(lowering.file, variable);
            lowering.builder.put_module_variable(v_id, value);
        }
        .FreeName => { lowering.emit_free_name_set(variable.name(), value); }
    }
}

pub fn emit_passed_value(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, mods: auto): ValueId! {
    if (text := find_source_path_text_if_named(allocator, lowering.file, variable, mods)?) {
        return lowering.emit_text(text.items.items);
    }
    return emit_value_of_module(allocator, lowering, lowering.file.file, builtin_of(variable), mods);
}

fn emit_path_of_own_file(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, mods: auto): ValueId! {
    if (text := find_source_path_text(allocator, lowering.file, variable, mods)?) {
        return lowering.emit_text(text.items.items);
    }
    return emit_value_of_module(allocator, lowering, lowering.file.file, builtin_of(variable), mods);
}

pub fn emit_own_directories(allocator: std.mem.Allocator, lowering: auto, mods: auto): ValueIdList! {
    let directories = ValueIdList.init(allocator);
    if (!has_source_path(lowering.file)) {
        const dir_val = get_commonjs_variable(allocator, lowering, CommonJsVariable.Dirname, mods)?;
        directories.items.append(dir_val)?;
    } else {
        const meta_dir = emit_value_of_module(allocator, lowering, lowering.file.file, BuiltinId.ImportMetaDir, mods)?;
        directories.items.append(meta_dir)?;
        let spellings = find_spellings_of_source_directory(allocator, lowering.file, mods)?;
        for (text of spellings.entries.items) { directories.items.append(lowering.emit_text(text.items.items))?; }
    }
    return move directories;
}

pub fn initialize_path_variables(allocator: std.mem.Allocator, lowering: auto, mods: auto)! {
    for (variable of VARIABLES_OF_ES_MODULE) {
        const src = find_file_source(lowering.file, variable, mods);
        if (src.kind != .ModuleVariable) continue;
        if (text := find_source_path_text_if_named(allocator, lowering.file, variable, mods)?) {
            const value = lowering.emit_text(text.items.items);
            set_commonjs_variable(allocator, lowering, variable, value, mods)?;
            continue;
        }
        const meta = emit_value_of_module(allocator, lowering, lowering.file.file, BuiltinId.ImportMeta, mods)?;
        const key = make_text_key(lowering.file, import_meta_member_name(variable));
        const value = lowering.emit_get(meta, mods.make_constant_property_name(key));
        set_commonjs_variable(allocator, lowering, variable, value, mods)?;
    }
}

pub fn emit_module_builtin(allocator: std.mem.Allocator, lowering: auto, builtin_val: BuiltinId, mods: auto): ValueId! {
    std.debug.assert(mods.table.entry(builtin_val).is_module_scope());
    if (lowering.file.inputs.modules.has_instances(lowering.file.file)) {
        if (builtin_val == BuiltinId.ImportMeta) { return mods.imports.emit_instance_import_meta(lowering, mods); }
        if (builtin_val == BuiltinId.ImportMetaUrl) {
            const meta = mods.imports.emit_instance_import_meta(lowering, mods);
            const key = make_text_key(lowering.file, "url");
            return lowering.emit_get(meta, mods.make_constant_property_name(key));
        }
    }
    let path_opt: WrapperPathResult? = if (is_commonjs_module(lowering.file))
        find_wrapper_path(allocator, lowering.file.builtins, builtin_val, mods)?
    else
        null;
    if (path_opt == null) { return emit_value_of_module(allocator, lowering, lowering.file.file, builtin_val, mods); }
    let path = move path_opt.?;
    let value = get_commonjs_variable(allocator, lowering, path.variable, mods)?;
    let idx: usize = path.properties.items.len;
    while (idx > 0) {
        idx -= 1;
        const property = path.properties.items[idx];
        const key = mods.imports.text_key_of_name(lowering.file, mods.table.entry(property).name, mods);
        value = lowering.emit_get(value, mods.make_constant_property_name(key));
        value = expect_module_value(lowering, property, value);
    }
    return value;
}

pub fn emit_entry_value(allocator: std.mem.Allocator, lowering: auto, variable: CommonJsVariable, mods: auto): ValueId! {
    std.debug.assert(body_form(lowering.file) == BodyForm.Wrapped);
    const value: ValueId = if (is_passed_by_wrapper(lowering.file, variable))
        lowering.builder.parameter(wrapper_parameter_index(variable))
    else
        emit_passed_value(allocator, lowering, variable, mods)?;
    return expect_variable(lowering, variable, value);
}
