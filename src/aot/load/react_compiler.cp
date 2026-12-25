// Source: bun-v1.5.0 src/aot/load/react_compiler.rs | Eco: decouple

pub const POSITION: u32 = 0;
pub const DECLARATIONS_PATH: []const u8 = "/$bun/react-compiler/runtime.d.ts";
pub const DECLARATIONS: []const u8 = "declare module \"react/compiler-runtime\" {\n  export function c(size: number): any[];\n}\n";

pub const Atom = u32; pub const FnId = u32;
pub const RARE_DIRECTIVE_IN_FUNCTION: u32 = 1 << 0;

pub enum ReactCompilerMode: u8 {
    Disabled, Enabled, All,
    fn is_enabled(): bool { return _ != .Disabled; }
}
pub enum Loader: u8 {
    Js, Jsx, Ts, Tsx, Json, Css, Text, Other,
    fn is_jsx(): bool { return _ == .Jsx || _ == .Tsx; }
    fn is_javascript_like(): bool { return _ == .Js || _ == .Jsx || _ == .Ts || _ == .Tsx; }
}
pub enum SourceKind: u8 { Program, Data, Asset }
pub enum TreeChange: u8 { Unchanged, Changed }
pub enum ModuleFormat: u8 { Esm, CommonJs }
pub struct Loc { start: i32 = -1 }
pub struct PathFilter { is_compiled: *const fn ([]const u8) bool }
pub struct ModuleName { namespace: []const u8, path: []const u8 }
pub struct PluginModule { namespace: []const u8, path: []const u8 }
pub struct ParsedSource { plugin_module: PluginModule?, loader: Loader, kind: SourceKind, has_compiled_components: bool = false }
pub struct DefineEntry { parts: []const []const u8 }
pub struct Define { entries: []const DefineEntry }
pub enum FnBodyKind: u8 { None, Expr, Block }
pub struct HirFn { anchor: u32, body: FnBodyKind }
pub struct ImportSpec { imported: Atom }
pub union(enum) ExprKind { Jsx: void, Ident: Atom, String: Atom, Dot: Atom, Other: void }
pub struct HirExpr { kind: ExprKind }
pub struct HirFile { text: []const u8, fns: []const HirFn, import_specs: []const ImportSpec, exprs: []const HirExpr, rare_syntax: u32 = 0 }
pub struct EarlyTransformRequest { path: []const u8, hir: HirFile, module_format: ModuleFormat, import_meta_main: bool? = null }
pub struct CompiledFunction { parameters_loc: Loc, fn_index: u32 }
pub struct AddedImport { path: []const u8, imported: []const u8, local: u32 }
pub struct AnchorEntry { anchor: u32, fn_id: FnId }

pub struct Interner {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 { return if (atom > 0 && atom <= _.entries.len) _.entries[atom - 1] else ""; }
}

pub struct LoadMessages {
    allocator: std.mem.Allocator,
    internal_errors: std.array_list.Managed(std.array_list.Managed(u8)),
    log_errors: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() {
        for (*e of _.internal_errors.items) e.deinit(); _.internal_errors.deinit();
        for (*e of _.log_errors.items) e.deinit(); _.log_errors.deinit();
    }
    fn report_internal_error(*_, msg: []const u8)! {
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(msg)?;
        _.internal_errors.append(copy)?;
    }
    fn add_error(*_, msg: []const u8)! {
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(msg)?;
        _.log_errors.append(copy)?;
    }
}

pub struct SourceProviderHandle {
    define_ref: (*const Define)? = null,
    compile_fn: *const fn (ModuleName, []const u8, Loader, ReactCompilerMode, bool, *CompilerOutput) bool,
    fn define(): (*const Define)? { return _.define_ref; }
}

pub fn is_hook_name(name: []const u8): bool {
    if (name.len < 4) return false;
    if (!std.mem.startsWith(u8, name, "use")) return false;
    const fourth = name[3];
    return fourth >= 'A' && fourth <= 'Z';
}

pub fn is_in_node_modules(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null || std.mem.indexOf(u8, path, "\\node_modules\\") != null;
}

fn count_char(bytes: []const u8, ch: u8): usize {
    let n: usize = 0;
    for (b of bytes) { if (b == ch) n += 1; }
    return n;
}

pub struct ReactCompiler {
    allocator: std.mem.Allocator,
    mode: ReactCompilerMode,
    filter: PathFilter? = null,
    binds_names_again: bool = false,
    defines_write_hook_names: bool = false,
    provider: *const SourceProviderHandle,
    messages: *LoadMessages,

    static fn init(allocator: std.mem.Allocator, mode: ReactCompilerMode, provider: *const SourceProviderHandle, messages: *LoadMessages): ReactCompiler {
        let writes_hooks = false;
        if (def := provider.define()) writes_hooks = writes_hook_name(def);
        return ReactCompiler{
            allocator: allocator, mode: mode, filter: null, binds_names_again: false,
            defines_write_hook_names: writes_hooks, provider: provider, messages: messages,
        };
    }

    fn with_filter(move _, filter: PathFilter?): ReactCompiler {
        let out = _;
        out.filter = filter;
        return out;
    }

    fn with_names_bound_again(move _, binds_names_again: bool): ReactCompiler {
        let out = _;
        out.binds_names_again = binds_names_again;
        return out;
    }

    fn applies_to(path: []const u8, loader: Loader): bool {
        let is_wanted = loader.is_jsx();
        if (f := _.filter) is_wanted = loader.is_javascript_like() && f.is_compiled(path);
        return _.mode.is_enabled() && is_wanted && !is_in_node_modules(path);
    }

    fn transform(atoms: *const Interner, request: *EarlyTransformRequest, source: *ParsedSource): TreeChange! {
        let provider_path = request.path;
        if (pm := source.plugin_module) provider_path = pm.path;
        if (!_.applies_to(provider_path, source.loader) || source.kind != .Program) return .Unchanged;
        const module = if (pm := source.plugin_module) ModuleName{ namespace: pm.namespace, path: pm.path }
            else ModuleName{ namespace: "file", path: provider_path };
        const compiled_opt = _.compile_components(atoms, request, module, source.loader)?;
        if (compiled_tree := compiled_opt) {
            if (_.binds_names_again) {
                const line = count_char(request.hir.text, '\n') + 1;
                * = line;
            }
            request.hir = compiled_tree;
            source.has_compiled_components = true;
            return .Changed;
        }
        return .Unchanged;
    }

    fn needs_declarations(source: *const ParsedSource): bool { return source.has_compiled_components; }

    fn compile_components(atoms: *const Interner, request: *const EarlyTransformRequest, module: ModuleName, loader: Loader): (HirFile?)! {
        const tree = &request.hir;
        if (tree.fns.len == 0) return null;
        if (!_.defines_write_hook_names && !may_hold_component_or_hook(tree, atoms)) return null;
        let output = CompilerOutput.init(_.allocator, tree);
        defer output.~init();
        let is_entry = true;
        if (m := request.import_meta_main) is_entry = m;
        const is_parsed = _.provider.compile_fn(module, tree.text, loader, _.mode, is_entry, &output);
        if (fail := output.failure) {
            switch (fail) {
                .Compiler text => _.report_compiler_error(text.items, request.path)?,
                .Writer name => _.report_unsupported_node(name, request.path)?,
            }
            return null;
        }
        if (is_parsed && output.has_writer) return output.into_file();
        return null;
    }

    fn report_unsupported_node(name: []const u8, path: []const u8)! {
        let msg = std.array_list.Managed(u8).init(_.allocator);
        defer msg.deinit();
        msg.appendSlice("React Compiler output has a ")?;
        msg.appendSlice(name)?;
        msg.appendSlice(" node in ")?;
        msg.appendSlice(path)?;
        _.messages.report_internal_error(msg.items)?;
    }

    fn report_name_bound_elsewhere(name: []const u8, line: usize, path: []const u8)! {
        let msg = std.array_list.Managed(u8).init(_.allocator);
        defer msg.deinit();
        let num_buf: [24]u8 = undefined;
        const line_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{line}) catch "0";
        msg.appendSlice("React Compiler output binds ")?;
        msg.appendSlice(name)?;
        msg.appendSlice(" of line ")?;
        msg.appendSlice(line_str)?;
        msg.appendSlice(" in ")?;
        msg.appendSlice(path)?;
        msg.appendSlice(" to another declaration")?;
        _.messages.report_internal_error(msg.items)?;
    }

    fn report_compiler_error(text: []const u8, path: []const u8)! {
        let msg = std.array_list.Managed(u8).init(_.allocator);
        defer msg.deinit();
        msg.appendSlice("React Compiler: ")?;
        msg.appendSlice(text)?;
        msg.appendSlice(" in \"")?;
        msg.appendSlice(path)?;
        msg.appendSlice("\"")?;
        _.messages.add_error(msg.items)?;
    }
}

fn writes_hook_name(define: *const Define): bool {
    for (entry of define.entries) {
        for (part of entry.parts) { if (is_hook_name(part)) return true; }
    }
    return false;
}

fn may_hold_component_or_hook(tree: *const HirFile, atoms: *const Interner): bool {
    if ((tree.rare_syntax & RARE_DIRECTIVE_IN_FUNCTION) != 0) return true;
    for (spec of tree.import_specs) { if (is_hook_name(atoms.bytes(spec.imported))) return true; }
    for (expr of tree.exprs) {
        switch (expr.kind) {
            .Jsx => return true,
            .Ident name => { if (is_hook_name(atoms.bytes(name))) return true; },
            .String name => { if (is_hook_name(atoms.bytes(name))) return true; },
            .Dot name => { if (is_hook_name(atoms.bytes(name))) return true; },
            .Other => {},
        }
    }
    return false;
}

pub union(enum) Failure {
    Compiler: std.array_list.Managed(u8),
    Writer: []const u8,
    ~init() { switch (_) { .Compiler s => s.deinit(), .Writer => {} } }
}

fn anchor_less_than(ctx: void, a: AnchorEntry, b: AnchorEntry): bool { * = ctx; return a.anchor < b.anchor; }

pub struct CompilerOutput {
    allocator: std.mem.Allocator,
    tree: *const HirFile,
    has_writer: bool = false,
    replaced_count: u32 = 0,
    added_imports_count: u32 = 0,
    failure: Failure? = null,
    functions_by_anchor: std.array_list.Managed(AnchorEntry),

    static fn init(allocator: std.mem.Allocator, tree: *const HirFile): CompilerOutput {
        return CompilerOutput{
            allocator: allocator, tree: tree,
            functions_by_anchor: std.array_list.Managed(AnchorEntry).init(allocator),
        };
    }

    ~init() {
        if (f := _.failure) f.~init();
        _.functions_by_anchor.deinit();
    }

    fn find_function(*_, parameters_loc: Loc): (FnId?)! {
        if (parameters_loc.start < 0) return null;
        const position = @as(u32, @intCast(parameters_loc.start));
        if (_.functions_by_anchor.items.len == 0) {
            let idx: usize = 0;
            while (idx < _.tree.fns.len) : (idx += 1) {
                if (_.tree.fns[idx].body != .None) {
                    _.functions_by_anchor.append(AnchorEntry{ anchor: _.tree.fns[idx].anchor, fn_id: @as(FnId, @intCast(idx)) })?;
                }
            }
            const empty_ctx: void = undefined;
            std.mem.sort(AnchorEntry, _.functions_by_anchor.items, empty_ctx, anchor_less_than);
        }
        let lo: usize = 0; let hi: usize = _.functions_by_anchor.items.len;
        while (lo < hi) { const m = lo + (hi - lo) / 2; if (_.functions_by_anchor.items[m].anchor <= position) lo = m + 1 else hi = m; }
        if (lo == 0) return null;
        return _.functions_by_anchor.items[lo - 1].fn_id;
    }

    fn function_compiled(*_, compiled: *const CompiledFunction)! {
        if (_.failure != null) return;
        const fid_opt = _.find_function(compiled.parameters_loc)?;
        if (fid := fid_opt) {
            * = fid;
            _.has_writer = true;
            _.replaced_count += 1;
        } else {
            _.failure = Failure{ Writer: "function at an unknown position" };
        }
    }

    fn imports_added(*_, imports: []const AddedImport) {
        if (_.has_writer) _.added_imports_count += @as(u32, @intCast(imports.len));
    }

    fn compilation_failed(*_, error_text: []const u8)! {
        if (f := _.failure) f.~init();
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(error_text)?;
        _.failure = Failure{ Compiler: copy };
    }

    fn into_file(): HirFile { return _.tree.*; }
}
