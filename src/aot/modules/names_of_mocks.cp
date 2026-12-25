// Source: bun-v1.5.0 src/aot/modules/names_of_mocks.rs | Eco: decouple

import load_proj from "../load/project.cp";
import failures_mod from "./failures.cp";

pub const FileId = load_proj.FileId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PropId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const PatId = u32;
pub const VarDeclId = u32;
pub const ParamId = u32;
pub const KNOWN_PROTO: u32 = 7;

pub struct NamesInMock {
    written: std.array_list.Managed(Atom),
    spreads_original: bool,
    static fn init(allocator: std.mem.Allocator): NamesInMock {
        return NamesInMock{ written: std.array_list.Managed(Atom).init(allocator), spreads_original: false };
    }
    ~init() { _.written.deinit(); }
}

pub struct FileExportsView { ctx: *!?, exports_of_file_fn: *const fn (*!?, FileId): []const Atom, forms_of_module_fn: *const fn (*!?, ModuleRef): []const ModuleRef }
pub struct FinishedMockNames {
    entries: std.AutoHashMap(u32, std.array_list.Managed(Atom)),
    ~init() { let it = _.entries.valueIterator(); while (v := it.next()) v.deinit(); _.entries.deinit(); }
}

pub struct NamesOfMocks {
    allocator: std.mem.Allocator,
    files: std.AutoHashMap(u32, (std.array_list.Managed(Atom))?),

    static fn init(allocator: std.mem.Allocator): NamesOfMocks {
        return NamesOfMocks{ allocator: allocator, files: std.AutoHashMap(u32, (std.array_list.Managed(Atom))?).init(allocator) };
    }

    ~init() {
        let it = _.files.valueIterator();
        while (v := it.next()) { if (list := v.*) { let owned = list; owned.deinit(); } }
        _.files.deinit();
    }

    fn add(*_, view: *const FileExportsView, module: ModuleRef, in_mock: (*const NamesInMock)?)! {
        for (form of view.forms_of_module_fn(view.ctx, module)) {
            switch (form) { .File mocked => _.addToFile(view, mocked, in_mock)?, else => {} }
        }
        switch (module) { .File mocked => _.addToFile(view, mocked, in_mock)?, else => {} }
    }

    fn addToFile(*_, view: *const FileExportsView, mocked: FileId, in_mock: (*const NamesInMock)?)! {
        const gop = _.files.getOrPut(mocked.raw)?;
        if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(Atom).init(_.allocator);
        if (mock := in_mock) {
            if (gop.value_ptr.* != null) {
                let list = gop.value_ptr.*.?;
                list.appendSlice(mock.written.items)?;
                if (mock.spreads_original) list.appendSlice(view.exports_of_file_fn(view.ctx, mocked))?;
                gop.value_ptr.* = list;
            }
        } else {
            if (existing := gop.value_ptr.*) { let owned = existing; owned.deinit(); }
            gop.value_ptr.* = null;
        }
    }

    fn finish(move _): FinishedMockNames! {
        let out = std.AutoHashMap(u32, std.array_list.Managed(Atom)).init(_.allocator);
        errdefer { let oit = out.valueIterator(); while (v := oit.next()) v.deinit(); out.deinit(); }
        let it = _.files.iterator();
        while (entry := it.next()) {
            if (list := entry.value_ptr.*) {
                let seen = std.AutoHashMap(Atom, void).init(_.allocator);
                defer seen.deinit();
                let deduped = std.array_list.Managed(Atom).init(_.allocator);
                errdefer deduped.deinit();
                for (name of list.items) {
                    const gop = seen.getOrPut(name)?;
                    if (!gop.found_existing) deduped.append(name)?;
                }
                let old = list;
                old.deinit();
                entry.value_ptr.* = null;
                out.put(entry.key_ptr.*, deduped)?;
            }
        }
        _.files.deinit();
        return FinishedMockNames{ entries: move out };
    }
}

pub enum PropKind: u8 { Init = 0, Spread = 1, Other = 2 }
pub union(enum) PropKey { Name: Atom, None: void, Private: void, Computed: void }
pub struct PropInfo { kind: PropKind, key: PropKey, value: ExprId }
pub struct CallInfo { callee: ExprId, args: []const ExprId }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: void }
pub struct FnInfo { is_generator: bool, body: FnBody }
pub union(enum) ExprKind { Call: CallInfo, Fn: FnId, Object: []const PropId, Ident: void, Await: ExprId, Other: void }
pub union(enum) StmtKind { Return: ExprId?, Other: void }
pub union(enum) DeclKind { Var: PatId, Param: PatId, Other: void }
pub union(enum) PatParent { Var: VarDeclId, Param: ParamId, Other: void }
pub struct VarDeclInfo { is_const: bool, init_expr: ExprId? }
pub union(enum) ScannedSite { Module: ModuleRef, Other: void }

pub struct MockReader {
    ctx: *!?,
    is_plugin_call_fn: *const fn (*!?, ExprId): bool,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKind,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    fn_info_fn: *const fn (*!?, FnId): FnInfo,
    fn_returns_fn: *const fn (*!?, FnId): []const StmtId,
    stmt_kind_fn: *const fn (*!?, StmtId): StmtKind,
    prop_info_fn: *const fn (*!?, PropId): PropInfo,
    symbol_binding_fn: *const fn (*!?, ExprId): SymbolId?,
    single_decl_fn: *const fn (*!?, SymbolId): DeclKind?,
    pat_parent_fn: *const fn (*!?, PatId): PatParent,
    var_decl_fn: *const fn (*!?, VarDeclId): VarDeclInfo,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    param_fn_fn: *const fn (*!?, ParamId): FnId,
    import_site_of_call_fn: *const fn (*!?, ExprId): usize?,
    import_site_kind_fn: *const fn (*!?, usize): ImportSiteKind,
    scanned_site_fn: *const fn (*!?, usize): ScannedSite,

    fn findNames(allocator: std.mem.Allocator, call: ExprId, mocked: ModuleRef?): (NamesInMock?)! {
        if (_.is_plugin_call_fn(_.ctx, call)) return null;
        const info = switch (_.expr_kind_fn(_.ctx, call)) { .Call c => c, else => return null };
        if (info.args.len < 2) return null;
        const factory = switch (_.expr_kind_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, info.args[1]))) { .Fn f => f, else => return null };
        const fn_info = _.fn_info_fn(_.ctx, factory);
        if (fn_info.is_generator) return null;
        let names = NamesInMock.init(allocator);
        errdefer names.~init();
        switch (fn_info.body) {
            .None => { names.~init(); return null; },
            .Expr value => { if (!_.addNamesOfLiteral(factory, value, mocked, &names)?) { names.~init(); return null; } },
            .Block => {
                for (stmt of _.fn_returns_fn(_.ctx, factory)) {
                    const ret_val = switch (_.stmt_kind_fn(_.ctx, stmt)) { .Return v => v, .Other => { names.~init(); return null; } };
                    if (rv := ret_val) {
                        if (!_.addNamesOfLiteral(factory, rv, mocked, &names)?) { names.~init(); return null; }
                    } else { names.~init(); return null; }
                }
            },
        }
        return move names;
    }

    fn addNamesOfLiteral(factory: FnId, value: ExprId, mocked: ModuleRef?, names: *NamesInMock): bool! {
        const props = switch (_.expr_kind_fn(_.ctx, _.skip_type_assertions_fn(_.ctx, value))) { .Object p => p, else => return false };
        for (prop_id of props) {
            const prop = _.prop_info_fn(_.ctx, prop_id);
            if (prop.kind == .Spread) {
                if (m := mocked) { if (_.isOriginal(factory, prop.value, m)) { names.spreads_original = true; continue; } }
                return false;
            }
            switch (prop.key) {
                .Name name => {
                    if (prop.kind == .Init && name == KNOWN_PROTO) return false;
                    names.written.append(name)?;
                },
                .None, .Private, .Computed => return false,
            }
        }
        return true;
    }

    fn isOriginal(factory: FnId, initial_value: ExprId, mocked: ModuleRef): bool {
        let value = _.skip_type_assertions_fn(_.ctx, initial_value);
        switch (_.expr_kind_fn(_.ctx, value)) {
            .Ident => {
                if (sym := _.symbol_binding_fn(_.ctx, value)) {
                    if (decl := _.single_decl_fn(_.ctx, sym)) {
                        switch (decl) {
                            .Var pat => switch (_.pat_parent_fn(_.ctx, pat)) {
                                .Var vd => {
                                    const info = _.var_decl_fn(_.ctx, vd);
                                    if (info.is_const) { if (ie := info.init_expr) value = _.skip_type_assertions_fn(_.ctx, ie); }
                                },
                                else => {},
                            },
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
        switch (_.expr_kind_fn(_.ctx, value)) { .Await promise => value = _.skip_type_assertions_fn(_.ctx, promise), else => {} }
        const call = switch (_.expr_kind_fn(_.ctx, value)) { .Call c => c, else => return false };
        if (site := _.import_site_of_call_fn(_.ctx, value)) {
            const is_runner = switch (_.import_site_kind_fn(_.ctx, site)) { .ImportByTestRunner, .RequireByTestRunner => true, else => false };
            const is_mocked = switch (_.scanned_site_fn(_.ctx, site)) { .Module named => named.eql(mocked), .Other => false };
            return is_runner && is_mocked;
        }
        const callee = _.skip_type_assertions_fn(_.ctx, call.callee);
        const sym = _.symbol_binding_fn(_.ctx, callee) ?? return false;
        const decl = _.single_decl_fn(_.ctx, sym) ?? return false;
        const pat = switch (decl) { .Param p => p, else => return false };
        const is_ident = switch (_.expr_kind_fn(_.ctx, callee)) { .Ident => true, else => false };
        const in_factory = switch (_.pat_parent_fn(_.ctx, pat)) { .Param param => _.param_fn_fn(_.ctx, param) == factory, else => false };
        return is_ident && _.is_stable_binding_fn(_.ctx, sym) && in_factory;
    }
}
