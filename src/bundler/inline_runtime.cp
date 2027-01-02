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

// ---------------------------------------------------------------------------
// Bun AST integration for `bun build --no-bundle` (non-Bun targets)
// ---------------------------------------------------------------------------
import bun from "bun";
import bun_options from "./options.zig";
import ParseTaskModule from "./ParseTask.zig";

const js_ast = bun.ast;
const js_parser = bun.js_parser;
const js_printer = bun.js_printer;
const logger = bun.logger;

let empty_stmts: [0]js_ast.Stmt = undefined;

pub struct AstRuntimeHelpers {
    code: []const u8,
    globals: []const []const u8,
}

pub struct AstRuntimeCache {
    map: bun.StringHashMapUnmanaged(AstRuntimeHelpers) = {},
}

pub struct PendingRuntimeInline {
    fn_name: []const u8,
    key: []const u8,
    names: []const []const u8,
}

fn appendAstFormatted(out: *std.array_list.Managed(u8), minify_ws: bool, piece: []const u8)! {
    if (!minify_ws) {
        out.appendSlice(piece)?;
        return;
    }
    for (b of piece) {
        if (!std.ascii.isWhitespace(b)) {
            out.append(b)?;
        }
    }
}

fn appendAstJoined(out: *std.array_list.Managed(u8), minify_ws: bool, items: []const []const u8)! {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) appendAstFormatted(out, minify_ws, ", ")?;
        appendAstFormatted(out, minify_ws, items[i])?;
    }
}

fn wrapAstHelpers(
    allocator: std.mem.Allocator,
    opts: *const bun_options.BundleOptions,
    helpers: AstRuntimeHelpers,
    ast: *const js_ast.Ast,
    fn_name: []const u8,
    names: []const []const u8,
): ![]const u8 {
    let shadowed = std.array_list.Managed([]const u8).init(allocator);
    const syms = ast.symbols.slice();
    for (g of helpers.globals) {
        if (member := ast.module_scope.members.get(g)) {
            const idx = member.ref.innerIndex();
            if (idx < syms.len && syms[idx].kind != .unbound) {
                shadowed.append(g)?;
            }
        }
    }

    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice("function ")?;
    appendAstFormatted(&out, opts.minify_whitespace, fn_name)?;
    appendAstFormatted(&out, opts.minify_whitespace, "() {\n")?;
    if (shadowed.items.len > 0) {
        appendAstFormatted(&out, opts.minify_whitespace, "  var { ")?;
        appendAstJoined(&out, opts.minify_whitespace, shadowed.items)?;
        appendAstFormatted(&out, opts.minify_whitespace, " } = globalThis;\n")?;
    }
    out.appendSlice(helpers.code)?;
    appendAstFormatted(&out, opts.minify_whitespace, "  return (")?;
    appendAstFormatted(&out, opts.minify_whitespace, fn_name)?;
    appendAstFormatted(&out, opts.minify_whitespace, " = ((all) => () => all)(")?;
    appendAstFormatted(&out, opts.minify_whitespace, if (opts.minify_identifiers) "[" else "{ ")?;
    appendAstJoined(&out, opts.minify_whitespace, names)?;
    appendAstFormatted(&out, opts.minify_whitespace, if (opts.minify_identifiers) "]" else " }")?;
    appendAstFormatted(&out, opts.minify_whitespace, "))();\n}\n")?;
    return out.items;
}

/// Replaces a `bun:wrap` runtime import in `ast` with calls to an inline helper
/// function, returning metadata needed to emit the helper body after printing.
pub fn prepareRuntimeImport(
    allocator: std.mem.Allocator,
    opts: *const bun_options.BundleOptions,
    ast: *js_ast.Ast,
): !PendingRuntimeInline? {
    if (opts.target.isBun()) return null;

    let parts = ast.parts.slice();
    let runtime_part_idx: usize? = null;
    let p: usize = 0;
    while (p < parts.len) : (p += 1) {
        if (parts[p].tag == .runtime && parts[p].stmts.len == 1 && parts[p].stmts[0].data == .s_import) {
            runtime_part_idx = p;
            break;
        }
    }
    const part_idx = runtime_part_idx ?? return null;
    const imp = parts[part_idx].stmts[0].data.s_import;
    parts[part_idx].stmts = empty_stmts[0..0];

    let names = std.array_list.Managed([]const u8).init(allocator);
    let key_buf = std.array_list.Managed(u8).init(allocator);
    for (item of imp.items) {
        names.append(item.alias)?;
        key_buf.appendSlice(item.alias)?;
    }
    const key = key_buf.items;
    const h: u32 = @as(u32, @truncate(bun.hash(key)));
    const prefix: []const u8 = if (opts.minify_identifiers) "$" else "__helpers_";
    const fn_name = std.fmt.allocPrint(allocator, "{s}{x:0>8}", .{ prefix, h })?;

    let syms = ast.symbols.slice();
    const ns_idx = imp.namespace_ref.innerIndex();
    if (ns_idx < syms.len) {
        syms[ns_idx].kind = .unbound;
        syms[ns_idx].original_name = fn_name;
    }

    let idx: usize = 0;
    for (item of imp.items) {
        const access = if (opts.minify_identifiers)
            std.fmt.allocPrint(allocator, "{s}()[{d}]", .{ fn_name, idx })?
        else
            std.fmt.allocPrint(allocator, "{s}().{s}", .{ fn_name, item.alias })?;
        if (ref_val := item.name.ref) {
            const s_idx = ref_val.innerIndex();
            if (s_idx < syms.len) {
                syms[s_idx].kind = .unbound;
                syms[s_idx].original_name = access;
            }
        }
        idx += 1;
    }

    return PendingRuntimeInline{
        fn_name: fn_name,
        key: key,
        names: names.items,
    };
}

fn printAstHelpers(
    allocator: std.mem.Allocator,
    opts: *const bun_options.BundleOptions,
    names: []const []const u8,
): !AstRuntimeHelpers {
    const runtime_source = ParseTaskModule.getRuntimeSourceForFormat(opts.target, .iife).source;
    let temp_log = logger.Log.init(allocator);
    const empty_define = bun_options.Define.init(allocator, null, null, false, false)?;

    let parser_options = js_parser.Parser.Options.init(bun_options.JSX.Pragma{}, .js);
    parser_options.bundle = true;
    parser_options.tree_shaking = true;
    parser_options.features.allow_runtime = false;
    parser_options.features.minify_syntax = opts.minify_syntax;
    parser_options.features.minify_identifiers = opts.minify_identifiers;

    let parser = js_parser.Parser.init(parser_options, &temp_log, &runtime_source, empty_define, allocator)?;
    const parse_res = parser.parse()?;
    let runtime = switch (parse_res) {
        .ast => |rt| rt,
        else => return error.ParserError,
    };

    let is_live = bun.bit_set.AutoBitSet.initEmpty(allocator, runtime.parts.len)?;
    let globals = std.array_list.Managed([]const u8).init(allocator);
    globals.append("undefined")?;

    let pending = std.array_list.Managed(js_ast.Ref).init(allocator);
    for (wanted of names) {
        if (exp := runtime.named_exports.get(wanted)) {
            pending.append(exp.ref)?;
        }
    }

    const rt_syms = runtime.symbols.slice();
    const rt_parts = runtime.parts.slice();
    while (ref := pending.pop()) {
        const s_idx = ref.innerIndex();
        if (s_idx < rt_syms.len) {
            const sym = &rt_syms[s_idx];
            if (sym.kind == .unbound) {
                let exists = false;
                for (g of globals.items) {
                    if (std.mem.eql(u8, g, sym.original_name)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    globals.append(sym.original_name)?;
                }
            }
        }
        if (part_indices := runtime.top_level_symbols_to_parts.get(ref)) {
            for (p_idx of part_indices.slice()) {
                const idx = @as(usize, p_idx);
                if (idx < rt_parts.len && !is_live.isSet(idx)) {
                    is_live.set(idx);
                    pending.appendSlice(rt_parts[idx].symbol_uses.keys())?;
                }
            }
        }
    }

    let p_i: usize = 0;
    while (p_i < rt_parts.len) : (p_i += 1) {
        if (!is_live.isSet(p_i)) {
            rt_parts[p_i].stmts = empty_stmts[0..0];
        }
        for (stmt of rt_parts[p_i].stmts) {
            if (stmt.data == .s_local) {
                stmt.data.s_local.is_export = false;
            }
        }
    }

    let member_it = runtime.module_scope.members.valueIterator();
    while (member := member_it.next()) {
        const s_idx = member.ref.innerIndex();
        if (s_idx < rt_syms.len) {
            rt_syms[s_idx].must_not_be_renamed = true;
        }
    }

    let runtime_symbols = runtime.symbols;
    let symbols_slice: [1]js_ast.Symbol.List = [runtime_symbols];
    const symbols_nested = js_ast.Symbol.NestedList.fromBorrowedSliceDangerous(&symbols_slice);
    let printer = js_printer.BufferPrinter.init(js_printer.BufferWriter.init(allocator));
    const empty_mangled_props = std.AutoArrayHashMapUnmanaged(js_ast.Ref, []const u8){};
    let print_options = js_printer.Options{
        minify_whitespace: opts.minify_whitespace,
        minify_syntax: opts.minify_syntax,
        minify_identifiers: opts.minify_identifiers,
        print_dce_annotations: opts.emit_dce_annotations,
        mangled_props: &empty_mangled_props,
    };
    print_options.indent.count = 1;
    * = js_printer.printAst(
        *js_printer.BufferPrinter,
        &printer,
        runtime,
        js_ast.Symbol.Map.initList(symbols_nested),
        &runtime_source,
        false,
        print_options,
        false,
    )?;

    return AstRuntimeHelpers{
        code: printer.ctx.written,
        globals: globals.items,
    };
}

/// Emits the inline helper function body to append after the printed file.
pub fn emitRuntimeHelpers(
    allocator: std.mem.Allocator,
    opts: *const bun_options.BundleOptions,
    cache: *AstRuntimeCache,
    ast: *const js_ast.Ast,
    pending: PendingRuntimeInline,
): ![]const u8 {
    if (hit := cache.map.get(pending.key)) {
        return wrapAstHelpers(allocator, opts, hit, ast, pending.fn_name, pending.names);
    }
    const helpers = printAstHelpers(allocator, opts, pending.names)?;
    cache.map.put(allocator, pending.key, helpers)?;
    return wrapAstHelpers(allocator, opts, helpers, ast, pending.fn_name, pending.names);
}
