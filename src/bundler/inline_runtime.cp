// Source: bun-v1.5.0 src/bundler/inline_runtime.rs | Eco: decouple
//! Inline runtime helpers for unbundled files targeting non-Bun platforms.
import input_source_map from "./input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const OwnedList = input_source_map.OwnedList;

pub err InlineRuntimeError { ParserError, PrintError, OutOfMemory }
pub enum Target: u8 { Browser = 0, Bun = 1, Node = 2, fn isBun(): bool { return _ == .Bun; } }
pub enum SymbolKind: u8 { Unbound = 0, Local = 1, Hoisted = 2, Other = 3 }
pub enum PartTag: u8 { None = 0, Runtime = 1 }

pub struct BundleOptions {
    target: Target = .Browser, minify_whitespace: bool = false, minify_syntax: bool = false,
    minify_identifiers: bool = false, emit_dce_annotations: bool = false,
}

pub struct Symbol {
    kind: SymbolKind = .Unbound, original_name: OwnedBytes, must_not_be_renamed: bool = false,
    static fn init(kind: SymbolKind, name: []const u8): Symbol { return Symbol{ kind: kind, original_name: OwnedBytes.fromSlice(name) }; }
    ~init() { _.original_name.~init(); }
}

pub struct ScopeMember { name: []const u8, symbol_index: u32 }
pub struct RuntimeImportItem { alias: []const u8, symbol_index: u32 }
pub struct NamedExport { name: []const u8, symbol_index: u32 }
pub struct SymbolToPart { symbol_index: u32, part_index: u32 }

pub struct RuntimeImportPart {
    tag: PartTag = .None, cleared: bool = false, namespace_symbol: u32 = 0,
    items: OwnedList<RuntimeImportItem>, symbol_uses: OwnedList<u32>, is_export_local: bool = false,
    static fn init(): RuntimeImportPart {
        return RuntimeImportPart{ items: OwnedList<RuntimeImportItem>.init(), symbol_uses: OwnedList<u32>.init() };
    }
    ~init() { _.items.~init(); _.symbol_uses.~init(); }
}

pub struct ModuleAst {
    symbols: OwnedList<Symbol>, module_scope_members: OwnedList<ScopeMember>, parts: OwnedList<RuntimeImportPart>,
    named_exports: OwnedList<NamedExport>, top_level_symbols_to_parts: OwnedList<SymbolToPart>,

    static fn init(): ModuleAst {
        return ModuleAst{
            symbols: OwnedList<Symbol>.init(), module_scope_members: OwnedList<ScopeMember>.init(),
            parts: OwnedList<RuntimeImportPart>.init(), named_exports: OwnedList<NamedExport>.init(),
            top_level_symbols_to_parts: OwnedList<SymbolToPart>.init(),
        };
    }

    fn isGlobalShadowed(name: []const u8): bool {
        for (m of _.module_scope_members.slice()) {
            if (std.mem.eql(u8, m.name, name)) {
                const idx = @as(usize, m.symbol_index);
                if (idx < _.symbols.len()) return _.symbols.slice()[idx].kind != .Unbound;
            }
        }
        return false;
    }

    fn pinSymbol(*_, symbol_index: u32, text: []const u8) {
        const idx = @as(usize, symbol_index);
        if (idx >= _.symbols.len()) return;
        const sym = &_.symbols.sliceMut()[idx];
        sym.kind = .Unbound;
        sym.original_name.~init();
        sym.original_name = OwnedBytes.fromSlice(text);
    }

    ~init() {
        for (*s of _.symbols.sliceMut()) { s.~init(); } _.symbols.~init(); _.module_scope_members.~init();
        for (*p of _.parts.sliceMut()) { p.~init(); } _.parts.~init();
        _.named_exports.~init(); _.top_level_symbols_to_parts.~init();
    }
}

/// The declarations of some helpers and of what unbound globals they use.
pub struct Helpers {
    code: OwnedBytes, globals: OwnedList<OwnedBytes>,

    fn wrap(options: BundleOptions, file: *const ModuleAst, fn_name: []const u8, names: []const []const u8): OwnedBytes {
        let shadowed = OwnedList<[]const u8>.init();
        for (g of _.globals.slice()) { if (file.isGlobalShadowed(g.slice())) shadowed.append(g.slice()); }
        let code = OwnedBytes.fromSlice("function ");
        appendFormatted(&code, options.minify_whitespace, fn_name);
        appendFormatted(&code, options.minify_whitespace, "() {\n");
        if (shadowed.len() > 0) {
            appendFormatted(&code, options.minify_whitespace, "  var { ");
            appendJoined(&code, options.minify_whitespace, shadowed.slice());
            appendFormatted(&code, options.minify_whitespace, " } = globalThis;\n");
        }
        code.appendSlice(_.code.slice());
        appendFormatted(&code, options.minify_whitespace, "  return (");
        appendFormatted(&code, options.minify_whitespace, fn_name);
        appendFormatted(&code, options.minify_whitespace, " = ((all) => () => all)(");
        appendFormatted(&code, options.minify_whitespace, if (options.minify_identifiers) "[" else "{ ");
        appendJoined(&code, options.minify_whitespace, names);
        appendFormatted(&code, options.minify_whitespace, if (options.minify_identifiers) "]" else " }");
        appendFormatted(&code, options.minify_whitespace, "))();\n}\n");
        return move code;
    }

    ~init() { _.code.~init(); for (*g of _.globals.sliceMut()) { g.~init(); } _.globals.~init(); }
}

pub struct CacheEntry { key: OwnedBytes, helpers: Helpers, ~init() { _.key.~init(); _.helpers.~init(); } }

/// Caches compiled runtime helper subsets keyed by concatenated helper names.
pub struct RuntimeCache {
    entries: OwnedList<CacheEntry>,
    static fn init(): RuntimeCache { return RuntimeCache{ entries: OwnedList<CacheEntry>.init() }; }
    fn findIndex(key: []const u8): usize? {
        const items = _.entries.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (std.mem.eql(u8, items[i].key.slice(), key)) return i; }
        return null;
    }
    fn put(*_, key: []const u8, move helpers: Helpers) {
        _.entries.append(CacheEntry{ key: OwnedBytes.fromSlice(key), helpers: move helpers });
    }
    ~init() { for (*e of _.entries.sliceMut()) { e.~init(); } _.entries.~init(); }
}

pub type RuntimeParserFn = *const fn (*!?, BundleOptions, *ModuleAst) bool;
pub type RuntimePrinterFn = *const fn (*!?, BundleOptions, *const ModuleAst, *OwnedBytes) bool;

fn appendFormatted(out: *OwnedBytes, minify_ws: bool, piece: []const u8) {
    if (!minify_ws) { out.appendSlice(piece); return; }
    for (b of piece) { if (!std.ascii.isWhitespace(b)) out.push(b); }
}

fn appendJoined(out: *OwnedBytes, minify_ws: bool, items: []const []const u8) {
    let i: usize = 0;
    while (i < items.len) : (i += 1) { if (i > 0) appendFormatted(out, minify_ws, ", "); appendFormatted(out, minify_ws, items[i]); }
}

/// Produces a collision-resistant function name from the helper key hash.
pub fn functionName(options: BundleOptions, key: []const u8): OwnedBytes {
    const h: u32 = @as(u32, @truncate(std.hash.Wyhash.hash(0, key)));
    let buf: [32]u8 = undefined;
    const prefix = if (options.minify_identifiers) "$" else "__helpers_";
    const formatted = std.fmt.bufPrint(&buf, "{s}{x:0>8}", .{ prefix, h }) catch return OwnedBytes.fromSlice("__helpers_00000000");
    return OwnedBytes.fromSlice(formatted);
}

pub fn printHelpers(
    options: BundleOptions, names: []const []const u8, ctx: *!?, parse_fn: RuntimeParserFn, print_fn: RuntimePrinterFn,
): Helpers!InlineRuntimeError {
    let runtime = ModuleAst.init();
    if (!parse_fn(ctx, options, &runtime)) return error.ParserError;
    let is_live = OwnedList<bool>.init();
    let i: usize = 0;
    while (i < runtime.parts.len()) : (i += 1) { is_live.append(false); }
    let globals = OwnedList<OwnedBytes>.init();
    globals.append(OwnedBytes.fromSlice("undefined"));
    let pending = OwnedList<u32>.init();
    for (wanted of names) {
        for (exp of runtime.named_exports.slice()) { if (std.mem.eql(u8, exp.name, wanted)) pending.append(exp.symbol_index); }
    }
    while (sym_idx := pending.pop()) {
        const s_idx = @as(usize, sym_idx);
        if (s_idx < runtime.symbols.len()) {
            const sym = &runtime.symbols.slice()[s_idx];
            if (sym.kind == .Unbound) {
                let exists = false;
                for (g of globals.slice()) { if (std.mem.eql(u8, g.slice(), sym.original_name.slice())) { exists = true; break; } }
                if (!exists) globals.append(OwnedBytes.fromSlice(sym.original_name.slice()));
            }
        }
        for (mapping of runtime.top_level_symbols_to_parts.slice()) {
            if (mapping.symbol_index != sym_idx) continue;
            const p_idx = @as(usize, mapping.part_index);
            if (p_idx < is_live.len() && !is_live.slice()[p_idx]) {
                is_live.sliceMut()[p_idx] = true;
                for (u of runtime.parts.slice()[p_idx].symbol_uses.slice()) { pending.append(u); }
            }
        }
    }
    let p: usize = 0;
    while (p < runtime.parts.len()) : (p += 1) {
        if (!is_live.slice()[p]) runtime.parts.sliceMut()[p].cleared = true;
        runtime.parts.sliceMut()[p].is_export_local = false;
    }
    for (m of runtime.module_scope_members.slice()) {
        const s_idx = @as(usize, m.symbol_index);
        if (s_idx < runtime.symbols.len()) runtime.symbols.sliceMut()[s_idx].must_not_be_renamed = true;
    }
    let printed = OwnedBytes.init();
    if (!print_fn(ctx, options, &runtime, &printed)) return error.PrintError;
    return Helpers{ code: move printed, globals: move globals };
}

/// Replaces a `bun:wrap` runtime import with inline helper calls and returns trailing helper code.
pub fn replaceRuntimeImport(
    options: BundleOptions, cache: *RuntimeCache, ast: *ModuleAst, ctx: *!?, parse_fn: RuntimeParserFn, print_fn: RuntimePrinterFn,
): OwnedBytes!InlineRuntimeError {
    if (options.target.isBun()) return OwnedBytes.init();
    let runtime_part_idx: usize? = null;
    let p: usize = 0;
    while (p < ast.parts.len()) : (p += 1) {
        if (ast.parts.slice()[p].tag == .Runtime && !ast.parts.slice()[p].cleared) { runtime_part_idx = p; break; }
    }
    const part_idx = runtime_part_idx ?? return OwnedBytes.init();
    ast.parts.sliceMut()[part_idx].cleared = true;
    let names = OwnedList<[]const u8>.init();
    let key = OwnedBytes.init();
    for (item of ast.parts.slice()[part_idx].items.slice()) { names.append(item.alias); key.appendSlice(item.alias); }
    const fn_name = functionName(options, key.slice());
    ast.pinSymbol(ast.parts.slice()[part_idx].namespace_symbol, fn_name.slice());
    let idx: usize = 0;
    for (item of ast.parts.slice()[part_idx].items.slice()) {
        let access = OwnedBytes.init();
        if (options.minify_identifiers) {
            let num_buf: [24]u8 = undefined;
            const num_s = std.fmt.bufPrint(&num_buf, "{d}", .{ idx }) catch "0";
            access.appendSlice(fn_name.slice()); access.appendSlice("()["); access.appendSlice(num_s); access.push(']');
        } else {
            access.appendSlice(fn_name.slice()); access.appendSlice("()."); access.appendSlice(item.alias);
        }
        ast.pinSymbol(item.symbol_index, access.slice());
        idx += 1;
    }
    if (hit := cache.findIndex(key.slice())) {
        return cache.entries.slice()[hit].helpers.wrap(options, ast, fn_name.slice(), names.slice());
    }
    const helpers = printHelpers(options, names.slice(), ctx, parse_fn, print_fn)?;
    const code = helpers.wrap(options, ast, fn_name.slice(), names.slice());
    cache.put(key.slice(), move helpers);
    return move code;
}
