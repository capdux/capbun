// Source: bun-v1.5.0 src/react_compiler/observer.rs | Eco: standalone
//! Lets the caller of the parser see each compiled function.
//!
//! The parser splices the compiler's output into its own AST. A caller that keeps a different tree for the same file
//! wraps the parse in `observe` and copies each function out before the parser minifies it.

pub struct Ref {
    source_index: u32,
    inner_idx: u32,
    fn innerIndex(): u32 { return _.inner_idx; }
    fn key(): u64 { return (@as(u64, _.source_index) << 32) | @as(u64, _.inner_idx); }
    fn eql(other: Ref): bool { return _.source_index == other.source_index && _.inner_idx == other.inner_idx; }
}

pub struct Loc { start: i32 }
pub struct FunctionFlags { bits: u32 }
pub struct CompilerError { code: u32, message: []const u8 }
pub struct AstArg { name: []const u8, loc: Loc }
pub struct AstSymbol { original_name: []const u8 }
pub struct ScopeMembers { count: usize }
pub struct LocPair { first: Loc, second: Loc }
pub struct ImportRecord { path: []const u8, kind: ImportKind }
pub enum ImportKind: u8 { stmt, require, dynamic_import }
pub enum JsxImportKind: u8 { jsx, jsxs, jsx_dev, fragment, create_element }
pub struct ImportItem { alias: []const u8, ref_val: Ref }
pub struct SImportStmt { import_record_index: u32, items: []const ImportItem }
pub enum AstStmtData { s_import: SImportStmt, other }
pub struct AstStmt { loc: Loc, data: AstStmtData }
pub enum AstExprData { e_dot: *const AstExpr!, e_identifier: Ref, e_import_identifier: Ref, other }
pub struct AstExpr { loc: Loc, data: AstExprData }

pub enum SymbolOrigin {
    source,
    namespace_member: Ref,
    local,
    outlined,
    jsx_import: JsxImportKind,
    memo_cache_sentinel,
    early_return_sentinel,
    import_item,
    import_namespace,
    raw_template,
}

pub struct ObservedSymbol { reference: Ref, name: []const u8, origin: SymbolOrigin }

pub struct CompiledFunction {
    parameters_loc: Loc,
    parameters: []const AstArg,
    flags: FunctionFlags,
    body: []const AstStmt,
    outlined: []const AstStmt,
    symbols: []const ObservedSymbol,
    import_records: []const ImportRecord,
}

pub struct AddedImport { path: []const u8, imported: []const u8, local: Ref }

pub struct ObserverVTable {
    function_compiled: *const fn (*!, *const CompiledFunction!) void,
    imports_added: *const fn (*!, []const AddedImport) void,
    compilation_failed: *const fn (*!, *const CompilerError!) void,
}

pub struct ObserverRef {
    ctx: *!,
    vtable: *const ObserverVTable!,
    fn functionCompiled(function: *const CompiledFunction!) { unsafe { _.vtable.function_compiled(_.ctx, function); } }
    fn importsAdded(imports: []const AddedImport) { unsafe { _.vtable.imports_added(_.ctx, imports); } }
    fn compilationFailed(error_val: *const CompilerError!) { unsafe { _.vtable.compilation_failed(_.ctx, error_val); } }
}

pub struct ImportAddResult { index: u32, namespace: Ref }

pub struct HostVTable {
    symbols: *const fn (*!) []const AstSymbol,
    module_members: *const fn (*!) *const ScopeMembers!,
    module_generated: *const fn (*!) []const Ref,
    import_records: *const fn (*!) []const ImportRecord,
    type_casts: *const fn (*!) []const LocPair,
    targets_with_defaults: *const fn (*!) []const LocPair,
    parentheses: *const fn (*!) []const LocPair,
    namespace_of_import_item: *const fn (*!, Ref) Ref?,
    is_raw_template: *const fn (*!, Ref) bool,
    is_module_level: *const fn (*!, Ref) bool,
    source: *const fn (*!) []const u8,
    ref_name: *const fn (*!, Ref) []const u8,
    members_for_loc: *const fn (*!, Loc) (*const ScopeMembers!)?,
    jsx_import: *const fn (*!, JsxImportKind) Ref,
    jsx_import_kind: *const fn (*!, Ref) JsxImportKind?,
    is_jsx_dev: *const fn (*!) bool,
    is_jsx_classic: *const fn (*!) bool,
    jsx_classic_factory: *const fn (*!, Loc) AstExpr,
    new_generated: *const fn (*!, []const u8) Ref,
    new_local: *const fn (*!, []const u8) Ref,
    new_import_item: *const fn (*!, []const u8) Ref,
    runtime_sentinel: *const fn (*!, bool) Ref,
    global_ref: *const fn (*!, []const u8) Ref,
    record_usage: *const fn (*!, Ref) void,
    record_import_property_use: *const fn (*!, *const AstExpr!, []const u8) bool,
    record_import_property_call: *const fn (*!, Ref, []const u8) void,
    add_import_record: *const fn (*!, []const u8, ImportKind) ImportAddResult,
}

pub struct HostRef { ctx: *!, vtable: *const HostVTable! }
pub struct OriginEntry { key: u64, origin: SymbolOrigin }
pub struct ImportPathEntry { index: u32, path: []u8 }

/// Minimal RAII dynamic buffer isolating allocator calls inside `unsafe`.
pub struct ObsList<T> {
    ptr: ([*]T)?,
    len_val: usize,
    cap_val: usize,

    static fn empty(): ObsList<T> { return ObsList<T>{ ptr: null, len_val: 0, cap_val: 0 }; }
    ~init() {
        if (p := _.ptr) { if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
    fn items(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn itemsMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return unsafe { const p: [*]T! = @ptrFromInt(@alignOf(T)); p[0..0] };
    }
    fn push(*_, val: T) {
        if (_.len_val == _.cap_val) {
            const next_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            let mem = unsafe { std.heap.c_allocator.alloc(T, next_cap) catch @panic("OOM") };
            if (p := _.ptr) {
                if (_.len_val > 0) @memcpy(mem[0.._.len_val], unsafe { p[0.._.len_val] });
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = mem.ptr; _.cap_val = next_cap;
        }
        if (p := _.ptr) { let dst = p; unsafe { dst[_.len_val] = val; } _.len_val += 1; }
    }
}

@tls let current_observation: (*Observation!)? = null;

pub struct RestoreGuard {
    prev: (*Observation!)?,
    ~init() { current_observation = _.prev; }
}

fn refLessThan(ctx: void, a: Ref, b: Ref): bool { * = ctx; return a.innerIndex() < b.innerIndex(); }

pub struct Observation {
    observer: ObserverRef,
    origins: ObsList<OriginEntry>,
    import_paths: ObsList<ImportPathEntry>,

    static fn init(observer: ObserverRef): Observation {
        return Observation{
            observer: observer,
            origins: ObsList<OriginEntry>.empty(),
            import_paths: ObsList<ImportPathEntry>.empty(),
        };
    }

    ~init() {
        _.origins.~init();
        for (entry of _.import_paths.items()) { unsafe { std.heap.c_allocator.free(entry.path); } }
        _.import_paths.~init();
    }

    fn putOrigin(*_, key: u64, origin: SymbolOrigin) {
        for (*e of _.origins.itemsMut()) {
            if (e.key == key) { e.origin = origin; return; }
        }
        _.origins.push(OriginEntry{ key: key, origin: origin });
    }

    fn getOrigin(key: u64): SymbolOrigin? {
        for (e of _.origins.items()) { if (e.key == key) return e.origin; }
        return null;
    }

    fn record(*_, host: HostRef): RecordingHost {
        return RecordingHost{
            host: host,
            obs: unsafe { _ },
            referenced: ObsList<Ref>.empty(),
        };
    }

    fn reportFunction(*_, host: HostRef, referenced: *ObsList<Ref>, function: CompiledFunction) {
        let items = referenced.itemsMut();
        const empty_ctx: void = undefined;
        std.mem.sort(Ref, items, empty_ctx, refLessThan);
        let unique_len: usize = 0;
        for (r of items) {
            if (unique_len == 0 || !items[unique_len - 1].eql(r)) {
                items[unique_len] = r;
                unique_len += 1;
            }
        }
        referenced.len_val = unique_len;

        let symbols = ObsList<ObservedSymbol>.empty();
        for (r of items[0..unique_len]) {
            const origin = _.originOf(host, r);
            const name = unsafe { host.vtable.ref_name(host.ctx, r) };
            symbols.push(ObservedSymbol{ reference: r, name: name, origin: origin });
            switch (origin) {
                .namespace_member => |ns| {
                    let already = false;
                    for (kr of items[0..unique_len]) { if (kr.eql(ns)) { already = true; break; } }
                    if (!already) {
                        for (ks of symbols.items()) { if (ks.reference.eql(ns)) { already = true; break; } }
                    }
                    if (!already) {
                        const ns_name = unsafe { host.vtable.ref_name(host.ctx, ns) };
                        symbols.push(ObservedSymbol{ reference: ns, name: ns_name, origin: .source });
                    }
                },
                else => {},
            }
        }
        let reported = function;
        reported.symbols = symbols.items();
        reported.import_records = unsafe { host.vtable.import_records(host.ctx) };
        _.observer.functionCompiled(unsafe { &reported });
    }

    fn originOf(host: HostRef, reference: Ref): SymbolOrigin {
        if (origin := _.getOrigin(reference.key())) return origin;
        if (kind := unsafe { host.vtable.jsx_import_kind(host.ctx, reference) }) return SymbolOrigin{ jsx_import: kind };
        if (unsafe { host.vtable.is_raw_template(host.ctx, reference) }) return .raw_template;
        if (unsafe { host.vtable.is_module_level(host.ctx, reference) }) return .source;
        if (ns := unsafe { host.vtable.namespace_of_import_item(host.ctx, reference) }) {
            if (unsafe { host.vtable.is_module_level(host.ctx, ns) }) return SymbolOrigin{ namespace_member: ns };
        }
        return .source;
    }

    fn reportImports(*_, statements: []const AstStmt) {
        let imports = ObsList<AddedImport>.empty();
        for (stmt of statements) {
            switch (stmt.data) {
                .s_import => |imp| {
                    let found_path: ([]const u8)? = null;
                    for (entry of _.import_paths.items()) {
                        if (entry.index == imp.import_record_index) { found_path = entry.path; break; }
                    }
                    if (p := found_path) {
                        for (item of imp.items) {
                            imports.push(AddedImport{ path: p, imported: item.alias, local: item.ref_val });
                        }
                    }
                },
                .other => {},
            }
        }
        _.observer.importsAdded(imports.items());
    }

    fn reportFailure(*_, error_val: *const CompilerError!) { _.observer.compilationFailed(error_val); }
}

/// Reports everything the compiler does on this thread to `observer` until `parse_fn` returns.
pub fn observe(observer: ObserverRef, parse_fn: *const fn (*!) void, parse_ctx: *!) {
    let observation = Observation.init(observer);
    const restore = RestoreGuard{ prev: current_observation };
    * = restore;
    current_observation = unsafe { &observation };
    parse_fn(parse_ctx);
}

/// Clears `current_observation` while `then_fn` runs, so only one reference exists at a time.
pub fn withObservation(then_fn: *const fn (*!, (*Observation!)?) void, then_ctx: *!) {
    const current = current_observation;
    current_observation = null;
    defer { current_observation = current; }
    then_fn(then_ctx, current);
}

/// Forwards to the parser's host and records which symbols the compiler creates and references.
pub struct RecordingHost {
    host: HostRef,
    obs: *Observation!,
    referenced: ObsList<Ref>,

    ~init() { _.referenced.~init(); }

    fn intoReferenced(move _): ObsList<Ref> { return move _.referenced; }

    fn add(*_, reference: Ref, origin: SymbolOrigin): Ref {
        unsafe { _.obs.putOrigin(reference.key(), origin); }
        _.referenced.push(reference);
        return reference;
    }

    fn symbols(): []const AstSymbol { return unsafe { _.host.vtable.symbols(_.host.ctx) }; }
    fn moduleMembers(): *const ScopeMembers! { return unsafe { _.host.vtable.module_members(_.host.ctx) }; }
    fn moduleGenerated(): []const Ref { return unsafe { _.host.vtable.module_generated(_.host.ctx) }; }
    fn importRecords(): []const ImportRecord { return unsafe { _.host.vtable.import_records(_.host.ctx) }; }
    fn typeCasts(): []const LocPair { return unsafe { _.host.vtable.type_casts(_.host.ctx) }; }
    fn targetsWithDefaults(): []const LocPair { return unsafe { _.host.vtable.targets_with_defaults(_.host.ctx) }; }
    fn parentheses(): []const LocPair { return unsafe { _.host.vtable.parentheses(_.host.ctx) }; }
    fn namespaceOfImportItem(item: Ref): Ref? { return unsafe { _.host.vtable.namespace_of_import_item(_.host.ctx, item) }; }
    fn isRawTemplate(ref_val: Ref): bool { return unsafe { _.host.vtable.is_raw_template(_.host.ctx, ref_val) }; }
    fn isModuleLevel(ref_val: Ref): bool { return unsafe { _.host.vtable.is_module_level(_.host.ctx, ref_val) }; }
    fn source(): []const u8 { return unsafe { _.host.vtable.source(_.host.ctx) }; }
    fn refName(ref_val: Ref): []const u8 { return unsafe { _.host.vtable.ref_name(_.host.ctx, ref_val) }; }
    fn membersForLoc(loc: Loc): (*const ScopeMembers!)? { return unsafe { _.host.vtable.members_for_loc(_.host.ctx, loc) }; }
    fn jsxImportKind(ref_val: Ref): JsxImportKind? { return unsafe { _.host.vtable.jsx_import_kind(_.host.ctx, ref_val) }; }
    fn isJsxDev(): bool { return unsafe { _.host.vtable.is_jsx_dev(_.host.ctx) }; }
    fn isJsxClassic(): bool { return unsafe { _.host.vtable.is_jsx_classic(_.host.ctx) }; }

    fn jsxImport(*_, kind: JsxImportKind): Ref {
        return _.add(unsafe { _.host.vtable.jsx_import(_.host.ctx, kind) }, SymbolOrigin{ jsx_import: kind });
    }

    fn jsxClassicFactory(*_, loc: Loc): AstExpr {
        const factory = unsafe { _.host.vtable.jsx_classic_factory(_.host.ctx, loc) };
        let root: *const AstExpr! = unsafe { &factory };
        while (true) {
            const data = unsafe { root.data };
            switch (data) {
                .e_dot => |target| { root = target; },
                .e_identifier => |r| { _.referenced.push(r); break; },
                .e_import_identifier => |r| { _.referenced.push(r); break; },
                .other => break,
            }
        }
        return factory;
    }

    fn newGenerated(*_, name: []const u8): Ref { return _.add(unsafe { _.host.vtable.new_generated(_.host.ctx, name) }, .outlined); }
    fn newLocal(*_, name: []const u8): Ref { return _.add(unsafe { _.host.vtable.new_local(_.host.ctx, name) }, .local); }
    fn newImportItem(*_, name: []const u8): Ref { return _.add(unsafe { _.host.vtable.new_import_item(_.host.ctx, name) }, .import_item); }

    fn runtimeSentinel(*_, early: bool): Ref {
        const reference = unsafe { _.host.vtable.runtime_sentinel(_.host.ctx, early) };
        const origin: SymbolOrigin = if (early) .early_return_sentinel else .memo_cache_sentinel;
        return _.add(reference, origin);
    }

    fn globalRef(*_, name: []const u8): Ref {
        const reference = unsafe { _.host.vtable.global_ref(_.host.ctx, name) };
        _.referenced.push(reference);
        return reference;
    }

    fn recordUsage(*_, ref_val: Ref) {
        _.referenced.push(ref_val);
        unsafe { _.host.vtable.record_usage(_.host.ctx, ref_val); }
    }

    fn recordImportPropertyUse(target: *const AstExpr!, name: []const u8): bool {
        return unsafe { _.host.vtable.record_import_property_use(_.host.ctx, target, name) };
    }

    fn recordImportPropertyCall(import_ref: Ref, name: []const u8) {
        unsafe { _.host.vtable.record_import_property_call(_.host.ctx, import_ref, name); }
    }

    fn addImportRecord(*_, path: []const u8, kind: ImportKind): ImportAddResult {
        const res = unsafe { _.host.vtable.add_import_record(_.host.ctx, path, kind) };
        const copied = unsafe { std.heap.c_allocator.dupe(u8, path) catch @panic("OOM") };
        unsafe { _.obs.import_paths.push(ImportPathEntry{ index: res.index, path: copied }); }
        return ImportAddResult{ index: res.index, namespace: _.add(res.namespace, .import_namespace) };
    }
}
