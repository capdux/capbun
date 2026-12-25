// Source: bun-v1.5.0 src/sema/import_sites/scan.rs | Eco: standalone
//! Collects statement, JSX, call, and macro import sites for a module.

pub type ExprId = u32;
pub type Atom = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub enum ImportSiteKind: u8 { Static, Dynamic, Require, JsxRuntime, JsxPackage, Other }
pub enum JsxMode: u8 { Classic, Automatic }

pub enum JsxImportKind: u8 {
    Jsx, Jsxs, JsxDev, Fragment, CreateElement,
    fn siteKind(): ImportSiteKind {
        return switch (_) {
            .Jsx, .Jsxs, .JsxDev, .Fragment => .JsxRuntime,
            .CreateElement => .JsxPackage,
        };
    }
}

pub struct JsxAutomatic { runtime_specifier: Atom = 0, package_specifier: Atom = 0 }
pub struct ImportSpecifier { is_constant: bool = true, atom: Atom = 0 }
pub struct ImportSite {
    kind: ImportSiteKind = .Static, specifier: ImportSpecifier = ImportSpecifier{},
    specifier_node: ExprId = EXPR_NONE, attributes: ExprId = EXPR_NONE,
    consults_resolver: bool = true, is_host_value: bool = false,
}
pub struct JsxSiteBuf {
    items: [2]ImportSite = [ ImportSite{}, ImportSite{} ], count: u8 = 0,
    fn slice(): []const ImportSite { return _.items[0.._.count]; }
}

pub struct ScanInputs {
    has_typescript_semantics: bool = false, preserves_unused_imports: bool = false,
    jsx_mode: JsxMode = .Classic, jsx_automatic: JsxAutomatic = JsxAutomatic{},
    jsx_imports: []const JsxImportKind = [], statement_sites: []const ImportSite = [],
    call_sites: []const ImportSite = [], unused_import_symbols: []const u32 = [],
    imports_used_only_in_dead_code: []const u32 = [], imports_used_without_a_read: []const u32 = [],
    pending_macro_calls: []const u32 = [], first_runtime_import: u32? = null,
    has_import_equals_require: bool = false, errors: []const u32 = [],
}

pub struct ImportScan {
    sites_ptr: ([*]ImportSite)? = null, sites_len: usize = 0,
    sites_by_kind_ptr: ([*]u32)? = null, sites_by_kind_len: usize = 0,
    first_call_site: u32 = 0, jsx_imports: []const JsxImportKind = [],
    unused_import_symbols: []const u32 = [], imports_used_only_in_dead_code: []const u32 = [],
    imports_used_without_a_read: []const u32 = [], pending_macro_calls: []const u32 = [],
    first_runtime_import: u32? = null, has_import_equals_require: bool = false,
    errors: []const u32 = [],

    fn sites(): []const ImportSite {
        if (_.sites_len == 0) return [];
        if (p := _.sites_ptr) return unsafe { p[0.._.sites_len] };
        return [];
    }

    fn sitesByKind(): []const u32 {
        if (_.sites_by_kind_len == 0) return [];
        if (p := _.sites_by_kind_ptr) return unsafe { p[0.._.sites_by_kind_len] };
        return [];
    }

    ~init() {
        if (_.sites_len > 0) { if (p := _.sites_ptr) unsafe { std.heap.c_allocator.free(p[0.._.sites_len]); } }
        if (_.sites_by_kind_len > 0) { if (p := _.sites_by_kind_ptr) unsafe { std.heap.c_allocator.free(p[0.._.sites_by_kind_len]); } }
        _.sites_ptr = null; _.sites_len = 0;
        _.sites_by_kind_ptr = null; _.sites_by_kind_len = 0;
    }
}

pub fn createJsxSites(mode: JsxMode, automatic: JsxAutomatic, imports: []const JsxImportKind): JsxSiteBuf {
    let out = JsxSiteBuf{};
    if (mode == .Classic) return out;
    const kinds: [2]ImportSiteKind = [ .JsxRuntime, .JsxPackage ];
    const specs: [2]Atom = [ automatic.runtime_specifier, automatic.package_specifier ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let needed = false;
        for (imp of imports) { if (imp.siteKind() == kinds[i]) { needed = true; break; } }
        if (needed) {
            out.items[out.count] = ImportSite{
                kind: kinds[i],
                specifier: ImportSpecifier{ is_constant: true, atom: specs[i] },
            };
            out.count += 1;
        }
    }
    return out;
}

fn sortSitesByKind(sites: []const ImportSite, order: []u32) {
    let i: usize = 1;
    while (i < order.len) : (i += 1) {
        const key = order[i];
        const key_kind = @intFromEnum(sites[key].kind);
        let j = i;
        while (j > 0 && @intFromEnum(sites[order[j - 1]].kind) > key_kind) : (j -= 1) order[j] = order[j - 1];
        order[j] = key;
    }
}

pub fn collectImportSites(inputs: ScanInputs): ImportScan {
    const trims = inputs.has_typescript_semantics;
    const jsx_buf = createJsxSites(inputs.jsx_mode, inputs.jsx_automatic, inputs.jsx_imports);
    const jsx_slice = jsx_buf.slice();
    const stmt_total = inputs.statement_sites.len + jsx_slice.len;
    const total = stmt_total + inputs.call_sites.len;
    let sites_ptr: ([*]ImportSite)? = null;
    let by_kind_ptr: ([*]u32)? = null;
    if (total > 0) {
        unsafe {
            const s_mem = std.heap.c_allocator.alloc(ImportSite, total) catch @panic("OOM");
            let k_mem = std.heap.c_allocator.alloc(u32, total) catch @panic("OOM");
            std.mem.copyForwards(ImportSite, s_mem[0..inputs.statement_sites.len], inputs.statement_sites);
            std.mem.copyForwards(ImportSite, s_mem[inputs.statement_sites.len..stmt_total], jsx_slice);
            std.mem.copyForwards(ImportSite, s_mem[stmt_total..total], inputs.call_sites);
            let idx: usize = 0;
            while (idx < total) : (idx += 1) k_mem[idx] = @intCast(idx);
            sortSitesByKind(s_mem, k_mem);
            sites_ptr = s_mem.ptr;
            by_kind_ptr = k_mem.ptr;
        }
    }
    const empty_u32: []const u32 = [];
    return ImportScan{
        sites_ptr: sites_ptr, sites_len: total,
        sites_by_kind_ptr: by_kind_ptr, sites_by_kind_len: total,
        first_call_site: @intCast(stmt_total), jsx_imports: inputs.jsx_imports,
        unused_import_symbols: if (trims) inputs.unused_import_symbols else empty_u32,
        imports_used_only_in_dead_code: if (trims) inputs.imports_used_only_in_dead_code else empty_u32,
        imports_used_without_a_read: if (trims) inputs.imports_used_without_a_read else empty_u32,
        pending_macro_calls: inputs.pending_macro_calls, first_runtime_import: inputs.first_runtime_import,
        has_import_equals_require: inputs.has_import_equals_require, errors: inputs.errors,
    };
}
