// Source: bun-v1.5.0 src/js_parser/commonjs_variables.rs | Eco: decouple

pub enum CjsSymbolKind: u8 { Unbound, Hoisted, Other }

pub struct KeywordRange {
    start: i32 = -1,
    len: i32 = 0,

    fn isEmpty(): bool { return _.len <= 0; }
}

pub struct CjsSymbol {
    original_name: []const u8,
    kind: CjsSymbolKind = .Unbound,
    use_count_estimate: u32 = 0,
    link: u32? = null,
}

pub struct ScopeMember {
    name: []const u8,
    ref_index: u32,
    loc_is_empty: bool,
}

pub struct EsModuleReason {
    why: []const u8,
    keyword: KeywordRange,
}

pub struct ExportsRootInfo {
    name: []const u8,
    range: KeywordRange,
}

pub struct CjsDeclSummary {
    binding_ref: u32,
    has_value: bool,
    value_is_module_exports: bool,
}

/// Parser state slice governing `exports` and `module` CommonJS wrapper semantics.
pub struct CommonJsState {
    exports_ref: u32 = 0,
    module_ref: u32 = 0,
    require_ref: u32 = 0,
    bundle: bool = false,
    is_typescript: bool = false,
    has_es_module_syntax: bool = false,
    may_be_commonjs_with_imports: bool = false,
    is_module_hidden: bool = false,
    has_commonjs_check_in_esm: bool = false,
    did_warn_about_commonjs_in_esm: bool = false,
    commonjs_named_exports_count: usize = 0,
    is_in_module_scope: bool = false,
    is_inside_single_stmt_body: bool = false,
    stmt_expr_is_assign: bool = false,
    is_control_flow_dead: bool = false,
    is_node_module: bool = false,
    esm_export_keyword: KeywordRange = KeywordRange{},
    top_level_await_keyword: KeywordRange = KeywordRange{},

    fn whyEsModule(): EsModuleReason? {
        if (!_.esm_export_keyword.isEmpty()) {
            return EsModuleReason{ why: "\"export\"", keyword: _.esm_export_keyword };
        }
        if (!_.top_level_await_keyword.isEmpty()) {
            return EsModuleReason{ why: "top-level \"await\"", keyword: _.top_level_await_keyword };
        }
        return null;
    }

    /// Computes initial `exports`/`module` kind (`Unbound` in ESM, `Hoisted` in CJS) and
    /// sets `may_be_commonjs_with_imports`.
    fn declareExportsAndModule(*_, source_contents: []const u8): CjsSymbolKind {
        const kind: CjsSymbolKind = if (_.whyEsModule() != null) .Unbound else .Hoisted;
        _.may_be_commonjs_with_imports = _.bundle
            && _.has_es_module_syntax
            && kind == .Hoisted
            && (std.mem.indexOf(u8, source_contents, "exports") != null
                || std.mem.indexOf(u8, source_contents, "module") != null);
        return kind;
    }

    fn isRedeclared(module_members: []const ScopeMember, name: []const u8, ref_index: u32): bool {
        for (m of module_members) {
            if (std.mem.eql(u8, m.name, name)) {
                return m.ref_index == ref_index && !m.loc_is_empty;
            }
        }
        return false;
    }

    /// Whether the only declaration of `exports` is `var exports` or `var exports = module.exports`.
    fn varExportsKeepsValue(symbols: []const CjsSymbol, decls: []const CjsDeclSummary): bool {
        let exports_sym_count: usize = 0;
        for (sym of symbols) {
            if (std.mem.eql(u8, sym.original_name, "exports")) exports_sym_count += 1;
        }
        if (exports_sym_count != 1) return false;
        for (decl of decls) {
            if (decl.binding_ref == _.exports_ref && (!decl.has_value || decl.value_is_module_exports)) {
                return true;
            }
        }
        return false;
    }

    /// Returns `true` if CommonJS named exports must be deoptimized due to rebound `exports`.
    fn shouldDeoptimizeReboundExports(
        module_members: []const ScopeMember,
        symbols: []const CjsSymbol,
        decls: []const CjsDeclSummary,
    ): bool {
        return _.isRedeclared(module_members, "exports", _.exports_ref)
            && (_.is_module_hidden || !_.varExportsKeepsValue(symbols, decls));
    }

    /// `var module` keeps the wrapper parameter; `var module = {}` hides it.
    fn scanForHiddenModule(
        *_,
        module_members: []const ScopeMember,
        symbols: []const CjsSymbol,
        decls: []const CjsDeclSummary,
    ) {
        if (!_.isRedeclared(module_members, "module", _.module_ref)) return;
        let linked: usize = 0;
        for (sym of symbols) {
            if (link := sym.link) {
                if (followCjsSymbols(symbols, link) == _.module_ref) linked += 1;
            }
        }
        let without_value: usize = 0;
        for (decl of decls) {
            if (!decl.has_value && followCjsSymbols(symbols, decl.binding_ref) == _.module_ref) {
                without_value += 1;
            }
        }
        _.is_module_hidden = without_value < linked + 1;
    }

    /// Removing a dead clause must not turn a CommonJS file into an ES module.
    fn countCommonJsUseInDeadClause(symbols: []CjsSymbol, ref_index: u32, change: i32) {
        if (_.has_es_module_syntax) return;
        if (ref_index != _.exports_ref && ref_index != _.module_ref && ref_index != _.require_ref) return;
        if (ref_index >= symbols.len) return;
        const cur: i64 = @as(i64, symbols[ref_index].use_count_estimate) + @as(i64, change);
        symbols[ref_index].use_count_estimate = if (cur <= 0) 0 else @intCast(@min(cur, std.math.maxInt(u32)));
    }

    /// Promotes unbound `exports`/`module` symbols to `Hoisted` so they do not leak as globals.
    fn bindExportsAndModule(symbols: []CjsSymbol) {
        const refs: [2]u32 = [_.exports_ref, _.module_ref];
        for (r of refs) {
            if (r < symbols.len && symbols[r].kind == .Unbound) {
                symbols[r].kind = .Hoisted;
            }
        }
    }

    /// Returns `true` when `typeof exports` / `typeof module` in a bundled ESM should fold to `undefined`.
    fn shouldFoldCommonJsCheckInEsm(*_, operand_ref: u32): bool {
        if (!_.is_typescript
            && _.bundle
            && (operand_ref == _.exports_ref || operand_ref == _.module_ref)
            && _.whyEsModule() != null)
        {
            _.has_commonjs_check_in_esm = true;
            return true;
        }
        return false;
    }

    /// What a `typeof exports`/`typeof module` check guards must not become a CJS named export.
    fn mayBeBehindCommonJsCheck(): bool {
        return _.has_commonjs_check_in_esm
            && _.commonjs_named_exports_count == 0
            && !(_.is_in_module_scope && !_.is_inside_single_stmt_body && _.stmt_expr_is_assign);
    }

    /// Returns warning info for `module.exports = ...` / `exports.foo = ...` in an ES module.
    fn checkCommonJsExportWarningInEsm(
        *_,
        root_name: []const u8,
        root_loc_start: i32,
        is_locally_declared: bool,
    ): ExportsRootInfo? {
        if (_.is_typescript || _.is_control_flow_dead || _.did_warn_about_commonjs_in_esm || _.is_node_module) {
            return null;
        }
        if (_.whyEsModule() == null || is_locally_declared) return null;
        if (!std.mem.eql(u8, root_name, "exports") && !std.mem.eql(u8, root_name, "module")) return null;
        _.did_warn_about_commonjs_in_esm = true;
        return ExportsRootInfo{
            name: root_name,
            range: KeywordRange{ start: root_loc_start, len: @intCast(root_name.len) },
        };
    }
}

fn followCjsSymbols(symbols: []const CjsSymbol, start: u32): u32 {
    let cur = start;
    while (cur < symbols.len) {
        if (next := symbols[cur].link) {
            if (next == cur) break;
            cur = next;
        } else break;
    }
    return cur;
}
