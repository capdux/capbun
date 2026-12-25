// Source: bun-v1.5.0 src/aot/compile/program_reach/elements.rs | Eco: decouple

pub const TOP_LEVEL: u32 = 0;
pub const FileId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const SymbolId = u32;

pub enum ImportSiteKind { JsxRuntime, JsxPackage, Import, ExportFrom, ExportStar, Other }
pub enum ModuleKind { SourceText, CommonJs, Data, Other }
pub enum JsxImport { Runtime, Fragment }
pub union(enum) ModuleRef { File: FileId, External: u32, Runtime: u16 }
pub union(enum) Part { Declarator: u32, Class: u32, Statement: StmtId, Bodies, ClassBodies: u32, InnerModule: u32 }
pub struct DefinedSym { file: FileId, id: SymbolId }
pub struct JsxBinding { site: ImportSiteKind, interest: Interest? }
pub struct UnitInfo { region_around: u32, has_class_checks: bool, part: Part, single_function: FnId? }
pub struct JsxExprInfo { end_pos: u32, is_dead_or_orphan: bool, callee_site: ImportSiteKind?, is_fragment: bool }
pub struct StmtElemEntry { statement: u32, target: ModuleRef }
pub struct EdgePair { from: u32, to: u32 }

pub union(enum) Interest {
    Request: ModuleRef,
    Unit: u32,
    Piece: u32,
    Binding: DefinedSym,
    TestedBinding: DefinedSym,
    CalledBinding: DefinedSym,
    KnownMember: DefinedSym,
    KnownVariable: DefinedSym,
    Lookup: DefinedSym,
    HandedOnObject: DefinedSym,
    Other,
}

pub struct ElementScan {
    file: FileId,
    has_no_bundle: bool,
    module_kind: ModuleKind,
    has_load_failure: bool,
    jsx_bindings: []const JsxBinding,
    site_targets: []const ModuleRef?,
    site_kinds: []const ImportSiteKind,
    has_missing_required: bool,
    jsx_exprs: []const JsxExprInfo,
    stmt_is_expr: []const bool,
    declared_fns: []const FnId,
    exported_units: []const u32,
    units: []const UnitInfo,
    region_to_stmt: []const u32,
    symbol_to_unit: []const u32?,
    interests: []std.array_list.Managed(Interest),
    statements_with_elements: *std.array_list.Managed(StmtElemEntry),
    runs_when_imported_flags: []const bool,

    fn add_imports_of_elements(*_, allocator: std.mem.Allocator)! {
        const sites: [2]ImportSiteKind = [ .JsxRuntime, .JsxPackage ];
        for (site of sites) {
            let gathered = std.array_list.Managed(Interest).init(allocator);
            defer gathered.deinit();
            for (b of _.jsx_bindings) {
                if (b.site == site) {
                    if (interest := b.interest) gathered.append(interest)?;
                }
            }
            const target = _.find_module_asked_for_elements_alone(site);
            let dropped_stmts: (std.array_list.Managed(u32))? = null;
            if (target != null) dropped_stmts = _.find_statements_dropped_with_elements(allocator, site)?;
            if (t := target) {
                if (*statements := dropped_stmts) {
                    defer statements.deinit();
                    const req = Interest{ Request: t };
                    retain_non_matching(&_.interests[TOP_LEVEL], req);
                    for (stmt of statements.items) {
                        const of_stmt = &_.interests[stmt];
                        of_stmt.appendSlice(gathered.items)?;
                        if (_.target_runs_when_imported(t)) of_stmt.append(req)?;
                        _.statements_with_elements.append(StmtElemEntry{ statement: stmt, target: t })?;
                    }
                    continue;
                }
            }
            _.interests[TOP_LEVEL].appendSlice(gathered.items)?;
        }
    }

    fn target_runs_when_imported(target: ModuleRef): bool {
        return switch (target) {
            .File => |f| f < _.runs_when_imported_flags.len && _.runs_when_imported_flags[f],
            else => true,
        };
    }

    fn find_site_target(site: ImportSiteKind): ModuleRef? {
        let i: usize = 0;
        while (i < _.site_kinds.len) : (i += 1) {
            if (_.site_kinds[i] == site) return _.site_targets[i];
        }
        return null;
    }

    fn find_module_asked_for_elements_alone(site: ImportSiteKind): ModuleRef? {
        if (_.has_no_bundle || _.module_kind != .SourceText || _.has_load_failure) return null;
        const target = _.find_site_target(site) ?? return null;
        let i: usize = 0;
        while (i < _.site_kinds.len) : (i += 1) {
            const other = _.site_kinds[i];
            const is_stmt = other == .JsxRuntime || other == .JsxPackage || other == .Import
                || other == .ExportFrom || other == .ExportStar;
            if (is_stmt && other != site) {
                if (other_target := _.site_targets[i]) {
                    if (module_ref_eql(other_target, target)) return null;
                }
            }
        }
        if (target != .External && _.has_missing_required) return null;
        return target;
    }

    fn find_statements_dropped_with_elements(
        allocator: std.mem.Allocator,
        site: ImportSiteKind,
    ): ((std.array_list.Managed(u32))?)! {
        let statements = std.array_list.Managed(u32).init(allocator);
        errdefer statements.deinit();
        for (expr of _.jsx_exprs) {
            if (expr.is_dead_or_orphan) continue;
            let matches_site = expr.is_fragment && site == .JsxRuntime;
            if (cs := expr.callee_site) { if (cs == site) matches_site = true; }
            if (!matches_site) continue;
            const last_pos = if (expr.end_pos > 0) expr.end_pos - 1 else 0;
            const stmt = if (last_pos < _.region_to_stmt.len) _.region_to_stmt[last_pos] else TOP_LEVEL;
            if (stmt == TOP_LEVEL) { statements.deinit(); return null; }
            if (std.mem.indexOfScalar(u32, statements.items, stmt) == null) statements.append(stmt)?;
        }
        if (statements.items.len == 0 || _.may_bundler_keep_any(allocator, statements.items)?) {
            statements.deinit();
            return null;
        }
        return statements;
    }

    fn may_bundler_keep_any(allocator: std.mem.Allocator, statements: []const u32): bool! {
        const region_count: usize = _.units.len + 1;
        let stays = std.array_list.Managed(bool).init(allocator);
        defer stays.deinit();
        stays.appendNTimes(false, region_count)?;
        stays.items[TOP_LEVEL] = true;
        let region: usize = 1;
        while (region < region_count) : (region += 1) {
            const unit = _.units[region - 1];
            let goes_unless_named = false;
            if (!unit.has_class_checks) {
                goes_unless_named = switch (unit.part) {
                    .Declarator, .Class => true,
                    .Statement => |s| _.stmt_is_expr[s],
                    .Bodies, .ClassBodies => if (fn_id := unit.single_function)
                        std.mem.indexOfScalar(FnId, _.declared_fns, fn_id) != null
                    else
                        false,
                    .InnerModule => false,
                };
            }
            if (_.region_to_stmt[region] == @as(u32, @intCast(region))
                && (unit.region_around != TOP_LEVEL || !goes_unless_named))
            {
                stays.items[region] = true;
            }
        }
        for (unit_idx of _.exported_units) stays.items[_.region_to_stmt[unit_idx + 1]] = true;
        if (any_kept(stays.items, statements)) return true;

        let edges = std.array_list.Managed(EdgePair).init(allocator);
        defer edges.deinit();
        let r: usize = 0;
        while (r < _.interests.len) : (r += 1) {
            for (interest of _.interests[r].items) {
                if (u := _.find_unit_named_by(interest)) {
                    edges.append(EdgePair{ from: _.region_to_stmt[r], to: _.region_to_stmt[u + 1] })?;
                }
            }
        }
        let pending = std.array_list.Managed(u32).init(allocator);
        defer pending.deinit();
        let idx: usize = 0;
        while (idx < region_count) : (idx += 1) {
            if (stays.items[idx]) pending.append(@intCast(idx))?;
        }
        while (pending.items.len > 0) {
            const naming = pending.pop().?;
            for (edge of edges.items) {
                if (edge.from == naming && !stays.items[edge.to]) {
                    stays.items[edge.to] = true;
                    pending.append(edge.to)?;
                }
            }
        }
        return any_kept(stays.items, statements);
    }

    fn find_unit_named_by(interest: Interest): u32? {
        return switch (interest) {
            .Unit, .Piece => |u| u,
            .Binding, .TestedBinding, .CalledBinding, .KnownMember, .KnownVariable, .Lookup, .HandedOnObject => |def| {
                if (def.file != _.file || def.id >= _.symbol_to_unit.len) return null;
                return _.symbol_to_unit[def.id];
            },
            .Request, .Other => null,
        };
    }
}

fn any_kept(stays: []const bool, statements: []const u32): bool {
    for (s of statements) { if (stays[s]) return true; }
    return false;
}

fn module_ref_eql(a: ModuleRef, b: ModuleRef): bool {
    return switch (a) {
        .File => |af| switch (b) { .File => |bf| af == bf, else => false },
        .External => |ae| switch (b) { .External => |be| ae == be, else => false },
        .Runtime => |ar| switch (b) { .Runtime => |br| ar == br, else => false },
    };
}

fn retain_non_matching(list: *std.array_list.Managed(Interest), needle: Interest) {
    let write_idx: usize = 0;
    for (item of list.items) {
        const same = item == .Request && needle == .Request && module_ref_eql(item.Request, needle.Request);
        if (!same) { list.items[write_idx] = item; write_idx += 1; }
    }
    list.items.len = write_idx;
}
