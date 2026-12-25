// Source: bun-v1.5.0 src/bundler/source_phase_imports.rs | Eco: decouple
//! `import source` and `import.source()` of a WebAssembly file, which is copied as an asset.
//! Bun and Node.js have the syntax, so the import stays and names the copy.
//! For a browser it becomes a plain import of a module that fetches and compiles the copy.

import ism from "./input_source_map.cp";
import sm from "./source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub err SourcePhaseError { BuildFailed, AllocFailed }

pub const NAMESPACE: []const u8 = "wasm-source";
pub const INVALID_INDEX: u32 = 0xFFFF_FFFF;
/// https://webassembly.github.io/esm-integration/js-api/#parse-a-webassembly-module
pub const COMPILE_OPTIONS: []const u8 =
    "{ builtins: [\"js-string\"], importedStringConstants: \"wasm:js/string-constants\" }";

pub enum ImportKind: u8 { Stmt = 0, Dynamic = 1, Other = 2 }
pub enum ImportPhase: u8 { Evaluation = 0, Defer = 1, Source = 2 }
pub enum Loader: u8 { Wasm = 0, File = 1, Js = 2, Other = 3 }
pub enum Target: u8 { Browser = 0, Bun = 1, Node = 2 }
pub enum Format: u8 { Esm = 0, Cjs = 1, Iife = 2 }
pub enum SideEffects: u8 { HasSideEffects = 0, NoSideEffectsPureData = 1 }
pub enum WrapKind: u8 { None = 0, Cjs = 1, Esm = 2 }
pub enum DevServerWasmKind: u8 { Fetched = 0, OnDisk = 1, Base64 = 2 }

pub const RECORD_WAS_UNRESOLVED: u16 = 1 << 0;
pub const RECORD_IS_UNUSED: u16 = 1 << 1;
pub const RECORD_IMPORTS_BUNDLED_SOURCE: u16 = 1 << 2;
pub const RECORD_IS_EXTERNAL_NO_SIDE_EFFECTS: u16 = 1 << 3;
pub const FILE_IMPORTED_AS_SOURCE: u16 = 1 << 0;

pub struct DevServerWasmFile {
    kind: DevServerWasmKind = .Fetched, base64: OwnedBytes = OwnedBytes.init(),
    ~init() { _.base64.~init(); }
}

/// `import.source()` for a browser. Globals go through `globalThis`, so that a bundle neither reserves nor `--define`s them.
/// A bare name that no import map has is relative to the page, as an asset under a relative public path is.
/// In Bun, `compileStreaming` does not keep the process alive, so a bundle on disk does without it.
pub fn runtimeHelper(): OwnedBytes {
    let out = OwnedBytes.init();
    out.appendSlice("\nvar __sources;\nexport var __importSource = async (specifier, meta) => {\n");
    out.appendSlice("  var g = globalThis, url = `${specifier}`, base = meta.url;\n");
    out.appendSlice("  if (!/^(\\.{0,2}\\/|[a-z][a-z\\d+.-]+:)/i.test(url))\n");
    out.appendSlice("    try {\n      url = meta.resolve(url);\n    } catch (error) {\n");
    out.appendSlice("      if (!(base = g.document?.baseURI)) throw error;\n    }\n");
    out.appendSlice("  url = new g.URL(url, base).href;\n");
    out.appendSlice("  return (__sources ||= {})[url] ||= g.fetch(url).then(async response => {\n");
    out.appendSlice("    if (!response.ok) throw new g.TypeError(`Failed to fetch WebAssembly module \"${response.url}\": ${response.status}`);\n");
    out.appendSlice("    var options = ");
    out.appendSlice(COMPILE_OPTIONS);
    out.appendSlice(";\n    return base.startsWith(\"http\") && response.headers.get(\"Content-Type\") === \"application/wasm\"\n");
    out.appendSlice("      ? g.WebAssembly.compileStreaming(response, options)\n");
    out.appendSlice("      : g.WebAssembly.compile(await response.arrayBuffer(), options);\n");
    out.appendSlice("  }).catch(error => {\n    delete __sources[url];\n    throw error;\n  });\n};\n");
    return move out;
}

/// For a file of the bundle, `linkBrowserModule` fills in the first import and the path.
fn browserModule(url: ([]const u8)?): OwnedBytes {
    let out = OwnedBytes.init();
    if (url == null) out.appendSlice("import \"bun:wrap\";\n");
    out.appendSlice("import { __importSource } from \"bun:wrap\";\nvar path = \"");
    if (u := url) sm.escapeContents(u, *out);
    out.appendSlice("\";\nexport default await __importSource(path, import.meta);\n");
    return move out;
}

/// The server code of a framework runs from memory, and what its build copies is public.
fn inlineModule(contents: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice("export default new WebAssembly.Module(Uint8Array.fromBase64(\"");
    sm.base64EncodeAppend(*out, contents);
    out.appendSlice("\"), ");
    out.appendSlice(COMPILE_OPTIONS);
    out.appendSlice(");\n");
    return move out;
}

pub struct SourceImportRecord {
    kind: ImportKind = .Stmt, phase: ImportPhase = .Evaluation, flags: u16 = 0, source_index: u32 = INVALID_INDEX,
    path_text: []const u8 = "", original_path: []const u8 = "", is_disabled: bool = false,
    has_attributes: bool = false, tag_cleared: bool = false, range_loc: u32 = 0, range_len: u32 = 0,
    owned_path: OwnedBytes = OwnedBytes.init(),
    fn hasFlag(mask: u16): bool { return (_.flags & mask) != 0; }
    ~init() { _.owned_path.~init(); }
}

/// It is outside the bundle although nobody made it external: a URL, or a call that is left to fail at run time.
fn isFetchedBySpecifier(record: SourceImportRecord): bool {
    const prefixes: [4][]const u8 = [ "data:", "http://", "https://", "//" ];
    let is_url = false;
    for (p of prefixes) { if (std.mem.startsWith(u8, record.path_text, p)) { is_url = true; break; } }
    const is_missing = record.is_disabled || record.hasFlag(RECORD_WAS_UNRESOLVED);
    return !record.hasFlag(RECORD_IS_UNUSED) && (is_url || (is_missing && record.kind == .Dynamic));
}

pub struct InputFileEntry {
    path_text: []const u8 = "", path_pretty: []const u8 = "", namespace: []const u8 = "file",
    ignored_suffix: []const u8 = "", contents: []const u8 = "", loader: Loader = .Other,
    has_key_loader: bool = false, target: Target = .Bun, flags: u16 = 0, side_effects: SideEffects = .HasSideEffects,
    fn isFile(): bool { return std.mem.eql(u8, _.namespace, "file"); }
}

pub struct NamedImportBinding { binding_ref: u64 = 0, import_record_index: u32 = 0 }
pub struct SourceBindingEntry { binding_ref: u64 = 0, file_index: u32 = 0 }
pub struct PendingImport { importer: usize = 0, index: usize = 0, file: usize = 0 }
pub struct PendingUrlImport { importer: usize = 0, index: usize = 0, url: []const u8 = "" }
pub struct UrlModulePair { url: []const u8 = "", module: u32 = 0 }
pub struct GeneratedPair { file: usize = 0, module: u32 = 0 }
pub struct TlaCheck { parent: u32 = INVALID_INDEX, depth: u32 = 0, import_record_index: u32 = 0 }

pub struct FileRecords {
    items: OwnedList<SourceImportRecord>, named_imports: OwnedList<NamedImportBinding>, first_local_str: OwnedBytes,
    static fn init(): FileRecords {
        return FileRecords{
            items: OwnedList<SourceImportRecord>.init(),
            named_imports: OwnedList<NamedImportBinding>.init(),
            first_local_str: OwnedBytes.init(),
        };
    }
    ~init() { for (*r of _.items.sliceMut()) { r.~init(); } _.items.~init(); _.named_imports.~init(); _.first_local_str.~init(); }
}

pub struct CopyReference {
    prefix: []const u8 = "", escaped_path: OwnedBytes,
    ~init() { _.escaped_path.~init(); }
}

pub type EnqueueParseFn = *const fn (*!?, []const u8, []const u8, []const u8, Target) i64;
pub type WaitForParseFn = *const fn (*!?) bool;
pub type CjsAwaitErrorFn = *const fn (*!?, usize, u32, u32, []const u8, []const u8) void;

fn fnvHash(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of data) { h ^= @as(u64, b); h *%= 0x100000001b3; }
    return h;
}

fn appendHexU64(out: *OwnedBytes, val: u64) {
    const hex = "0123456789abcdef";
    let v = val; let buf: [16]u8 = undefined; let n: usize = 0;
    if (v == 0) { out.push('0'); return; }
    while (v != 0) { buf[n] = hex[@as(usize, @intCast(v & 0xF))]; v >>= 4; n += 1; }
    while (n > 0) { n -= 1; out.push(buf[n]); }
}

fn appendDecU32(out: *OwnedBytes, val: u32) {
    let v = val; let buf: [10]u8 = undefined; let n: usize = 0;
    if (v == 0) { out.push('0'); return; }
    while (v != 0) { buf[n] = @as(u8, @intCast('0' + (v % 10))); v /= 10; n += 1; }
    while (n > 0) { n -= 1; out.push(buf[n]); }
}

/// Decoupled bundler state for `import source` / `import.source()` lowering and linking.
pub struct SourcePhaseBundler {
    format: Format = .Esm, has_plugins: bool = false, has_framework: bool = false,
    is_standalone_html: bool = false, is_executable: bool = false, estimated_file_loader_count: usize = 0,
    unique_key_prefix: []const u8 = "", files: OwnedList<InputFileEntry>,
    records_by_file: OwnedList<FileRecords>, files_of_source_bindings: OwnedList<SourceBindingEntry>,
    hook_ctx: *!? = null, enqueue_parse_fn: EnqueueParseFn? = null, wait_for_parse_fn: WaitForParseFn? = null,

    static fn init(format: Format): SourcePhaseBundler {
        return SourcePhaseBundler{
            format: format, files: OwnedList<InputFileEntry>.init(),
            records_by_file: OwnedList<FileRecords>.init(),
            files_of_source_bindings: OwnedList<SourceBindingEntry>.init(),
        };
    }

    fn isWasmFile(file: usize): bool {
        const entry = _.files.slice()[file];
        return switch (entry.loader) {
            .Wasm => true,
            // `--loader .wasm:file`, and not `with { type: "file" }`.
            .File => !entry.has_key_loader && std.mem.endsWith(u8, entry.path_text, ".wasm"),
            else => false,
        };
    }

    fn wasmFileForDevServer(file: usize, target: Target): DevServerWasmFile? {
        const entry = _.files.slice()[file];
        // A file that changed is loaded again without the `type` that it was imported with.
        const has_wasm_bytes = entry.loader == .File && std.mem.startsWith(u8, entry.contents, "\x00asm");
        if (!_.isWasmFile(file) && !has_wasm_bytes) return null;
        // `IS_LOADED_BY_PLUGIN` does not tell of a native plugin.
        const is_on_disk = entry.isFile() && !_.has_plugins;
        if (target == .Browser) return DevServerWasmFile{ kind: .Fetched };
        if (is_on_disk) return DevServerWasmFile{ kind: .OnDisk };
        let b64 = OwnedBytes.init();
        sm.base64EncodeAppend(*b64, entry.contents);
        return DevServerWasmFile{ kind: .Base64, base64: move b64 };
    }

    /// Runs when every file is parsed, because an `onLoad` plugin may choose the loader.
    fn bundleSourcePhaseImports(*_)!SourcePhaseError {
        if (_.format != .Esm) return;
        let imports = OwnedList<PendingImport>.init();
        let imports_of_urls = OwnedList<PendingUrlImport>.init();
        let importer: usize = 0;
        while (importer < _.records_by_file.len()) : (importer += 1) {
            const recs = _.records_by_file.slice()[importer].items.slice();
            let index: usize = 0;
            while (index < recs.len) : (index += 1) {
                const record = recs[index];
                if (record.phase != .Source) continue;
                if (record.source_index == INVALID_INDEX) {
                    if (_.files.slice()[importer].target == .Browser && isFetchedBySpecifier(record)) {
                        imports_of_urls.append(PendingUrlImport{ importer: importer, index: index, url: record.path_text });
                    }
                } else {
                    const file = @as(usize, record.source_index);
                    if (file < _.files.len() && _.isWasmFile(file)) {
                        imports.append(PendingImport{ importer: importer, index: index, file: file });
                    }
                }
            }
        }

        let modules_of_urls = OwnedList<UrlModulePair>.init();
        for (item of imports_of_urls.slice()) {
            let found_mod: u32? = null;
            for (pair of modules_of_urls.slice()) {
                if (std.mem.eql(u8, pair.url, item.url)) { found_mod = pair.module; break; }
            }
            let module_id: u32 = 0;
            if (m := found_mod) {
                module_id = m;
            } else {
                let name = OwnedBytes.fromSlice("url-");
                appendHexU64(*name, fnvHash(item.url));
                const text = browserModule(item.url);
                module_id = _.enqueueModuleOfSource(name.slice(), "", move text, .Browser)?;
                modules_of_urls.append(UrlModulePair{ url: item.url, module: module_id });
            }
            _.bundleSourceOfRecord(item.importer, item.index, module_id);
        }

        let generated = OwnedList<GeneratedPair>.init();
        for (item of imports.slice()) {
            _.files.sliceMut()[item.file].flags |= FILE_IMPORTED_AS_SOURCE;
            const module_opt = _.ensureModuleOfSource(item.file, *generated)?;
            _.bundleSourceOfRecord(item.importer, item.index, module_opt);
            if (module_opt == null) {
                for (nb of _.records_by_file.slice()[item.importer].named_imports.slice()) {
                    if (@as(usize, nb.import_record_index) == item.index) {
                        _.files_of_source_bindings.append(SourceBindingEntry{
                            binding_ref: nb.binding_ref, file_index: @as(u32, @intCast(item.file)),
                        });
                    }
                }
            }
        }
        if (generated.len() == 0 && modules_of_urls.len() == 0) return;

        if (wait_fn := _.wait_for_parse_fn) { if (!wait_fn(_.hook_ctx)) return error.BuildFailed; }
        for (g of generated.slice()) { _.markGeneratedModule(g.module); }
        for (u of modules_of_urls.slice()) { _.markGeneratedModule(u.module); }
        for (g of generated.slice()) {
            if (_.files.slice()[g.file].target == .Browser) _.linkBrowserModule(@as(usize, g.module), g.file);
        }
    }

    fn markGeneratedModule(*_, module_id: u32) {
        const idx = @as(usize, module_id);
        if (idx < _.files.len()) _.files.sliceMut()[idx].side_effects = .NoSideEffectsPureData;
        if (idx < _.records_by_file.len()) {
            for (*rec of _.records_by_file.sliceMut()[idx].items.sliceMut()) { rec.path_text = "bun:wrap"; }
        }
    }

    fn bundleSourceOfRecord(*_, importer: usize, index: usize, module_opt: u32?) {
        const record = *_.records_by_file.sliceMut()[importer].items.sliceMut()[index];
        record.flags |= RECORD_IMPORTS_BUNDLED_SOURCE;
        if (module := module_opt) {
            record.has_attributes = false;
            record.phase = .Evaluation;
            record.source_index = module;
            record.is_disabled = false;
            record.flags &= ~(RECORD_WAS_UNRESOLVED | RECORD_IS_EXTERNAL_NO_SIDE_EFFECTS);
        }
    }

    /// Two `export *` that give such bindings under one name are not ambiguous.
    fn bindTheSameSource(a: u64, b: u64): bool {
        let file_a: u32? = null; let file_b: u32? = null;
        for (entry of _.files_of_source_bindings.slice()) {
            if (entry.binding_ref == a) file_a = entry.file_index;
            if (entry.binding_ref == b) file_b = entry.file_index;
        }
        if (fa := file_a) { if (fb := file_b) return fa == fb; }
        return false;
    }

    /// In the text, the specifier would go to plugins, and the random placeholder into source maps and minified names.
    fn linkBrowserModule(*_, module: usize, file: usize) {
        if (module < _.records_by_file.len()) {
            const recs = _.records_by_file.sliceMut()[module].items.sliceMut();
            if (recs.len > 0) {
                recs[0].path_text = _.files.slice()[file].path_text;
                recs[0].original_path = "";
                recs[0].tag_cleared = true;
                recs[0].source_index = @as(u32, @intCast(file));
            }
            const placeholder = _.placeholderOfCopy(@as(u32, @intCast(file)));
            _.records_by_file.sliceMut()[module].first_local_str.~init();
            _.records_by_file.sliceMut()[module].first_local_str = move placeholder;
        }
        // The manifest of a page lists the copy only if tree shaking keeps the file.
        if (file < _.files.len()) _.files.sliceMut()[file].side_effects = .HasSideEffects;
    }

    /// `null`: an import of `file` keeps its phase.
    fn ensureModuleOfSource(*_, file: usize, generated: *OwnedList<GeneratedPair>): (u32?)!SourcePhaseError {
        const entry = _.files.slice()[file];
        if (entry.target != .Browser && !_.has_framework) return null;
        for (g of generated.slice()) {
            const other = _.files.slice()[g.file];
            if (other.target == entry.target && std.mem.eql(u8, other.namespace, entry.namespace)
                && std.mem.eql(u8, other.path_text, entry.path_text)
                && std.mem.eql(u8, other.ignored_suffix, entry.ignored_suffix)) return g.module;
        }
        const text = if (entry.target == .Browser) browserModule(null) else inlineModule(entry.contents);
        let name = entry.path_text;
        if (entry.isFile() && entry.path_pretty.len > 0) {
            name = entry.path_pretty;
            if (entry.ignored_suffix.len > 0 && std.mem.endsWith(u8, name, entry.ignored_suffix)) {
                name = name[0..name.len - entry.ignored_suffix.len];
            }
        }
        const module_id = _.enqueueModuleOfSource(name, entry.ignored_suffix, move text, entry.target)?;
        generated.append(GeneratedPair{ file: file, module: module_id });
        return module_id;
    }

    fn enqueueModuleOfSource(*_, name: []const u8, suffix: []const u8, move text: OwnedBytes, target: Target): u32!SourcePhaseError {
        let pretty = OwnedBytes.fromSlice(NAMESPACE);
        pretty.push(':'); pretty.appendSlice(name); pretty.appendSlice(suffix);
        if (enq := _.enqueue_parse_fn) {
            const res = enq(_.hook_ctx, name, pretty.slice(), text.slice(), target);
            if (res < 0) return error.AllocFailed;
            return @as(u32, @intCast(res));
        }
        const new_id = @as(u32, @intCast(_.files.len()));
        _.files.append(InputFileEntry{
            path_text: name, path_pretty: pretty.slice(), namespace: NAMESPACE,
            ignored_suffix: suffix, loader: .Js, target: target,
        });
        _.records_by_file.append(FileRecords.init());
        return new_id;
    }

    /// Makes each import that keeps its phase an external import of the copy. Until now it made the file reachable.
    fn pointSourcePhaseImportsAtCopies(*_, reachable: []const u32) {
        if (_.estimated_file_loader_count == 0) return;
        for (imp_u32 of reachable) {
            const importer = @as(usize, imp_u32);
            if (importer >= _.records_by_file.len()) continue;
            for (*record of _.records_by_file.sliceMut()[importer].items.sliceMut()) {
                if (record.phase != .Source || !record.hasFlag(RECORD_IMPORTS_BUNDLED_SOURCE)) continue;
                const placeholder = _.placeholderOfCopy(record.source_index);
                record.owned_path.~init();
                record.owned_path = move placeholder;
                record.path_text = record.owned_path.slice();
                record.has_attributes = false;
                record.source_index = INVALID_INDEX;
                record.flags |= RECORD_IS_EXTERNAL_NO_SIDE_EFFECTS;
            }
        }
    }

    /// Each query makes a module of its own. Bun does not resolve a bare `#hash`, and a `data:` URL has no query.
    fn queryOfCopy(index: u32): []const u8 {
        if (_.is_standalone_html) return "";
        const suffix = _.files.slice()[@as(usize, index)].ignored_suffix;
        return if (suffix.len > 0 && suffix[0] == '?') suffix else "";
    }

    fn placeholderOfCopy(index: u32): OwnedBytes {
        let out = OwnedBytes.fromSlice(_.unique_key_prefix);
        out.appendSlice(if (_.is_standalone_html) "A" else "M");
        appendDecU32(*out, index);
        out.appendSlice(_.queryOfCopy(index));
        return move out;
    }

    /// The prefix and the path that replace `placeholderOfCopy` in a string literal. They resolve against the chunk.
    fn referenceToCopy(target: Target, public_path: []const u8, chunk_dir: []const u8, copy: []const u8): CopyReference {
        const uses_public_path = if (target == .Browser)
            (std.mem.startsWith(u8, public_path, "/") || std.mem.indexOf(u8, public_path, "://") != null)
        else _.is_executable;
        let rel = copy;
        if (!uses_public_path && chunk_dir.len > 0 && std.mem.startsWith(u8, copy, chunk_dir)) {
            rel = copy[chunk_dir.len..];
            if (rel.len > 0 && (rel[0] == '/' || rel[0] == '\\')) rel = rel[1..];
        }
        let escaped = OwnedBytes.init();
        const hex = "0123456789abcdef";
        for (raw_b of rel) {
            const b = if (raw_b == '\\') '/' else raw_b;
            if (b >= ' ' && b <= '~' && b != '"' && b != '\\') {
                escaped.push(b);
            } else {
                escaped.appendSlice("\\u{"); escaped.push(hex[b >> 4]); escaped.push(hex[b & 0xF]); escaped.push('}');
            }
        }
        return CopyReference{ prefix: if (uses_public_path) public_path else "", escaped_path: move escaped };
    }

    ~init() {
        for (*rec of _.records_by_file.sliceMut()) { rec.~init(); }
        _.records_by_file.~init(); _.files.~init(); _.files_of_source_bindings.~init();
    }
}

/// Runtimes and servers know a WebAssembly file by its extension, and disagree on what these characters mean in a specifier.
pub fn makeImportable(output_path: *OwnedList<u8>) {
    for (*byte of output_path.sliceMut()) { if (byte.* == '%' || byte.* == '#' || byte.* == '?') byte.* = '_'; }
    if (!std.mem.endsWith(u8, output_path.slice(), ".wasm")) { for (b of ".wasm") { output_path.append(b); } }
}

pub struct LinkerCheckContext {
    sources: []const InputFileEntry = "", wraps: []const WrapKind = "", tla_checks: []const TlaCheck = "",
    records_by_file: []const FileRecords = "", reachable_files: []const u32 = "",
    ctx: *!? = null, report_fn: CjsAwaitErrorFn? = null,
}

/// The wrapper of a CommonJS file cannot await the module that stands for a source.
pub fn reportSourcesAwaitedInCommonjs(c: LinkerCheckContext) {
    for (file_u32 of c.reachable_files) {
        const file = @as(usize, file_u32);
        if (file >= c.wraps.len || c.wraps[file] != .Cjs) continue;
        let awaited = file;
        while (awaited < c.tla_checks.len) {
            const parent = @as(usize, c.tla_checks[awaited].parent);
            if (parent < c.tla_checks.len && c.tla_checks[parent].depth < c.tla_checks[awaited].depth) awaited = parent else break;
        }
        if (awaited != file && awaited < c.sources.len && std.mem.eql(u8, c.sources[awaited].namespace, NAMESPACE)) {
            const rec = c.records_by_file[file].items.slice()[@as(usize, c.tla_checks[file].import_record_index)];
            if (cb := c.report_fn) {
                cb(c.ctx, file, rec.range_loc, rec.range_len,
                    "This file is bundled as CommonJS, so it cannot depend on \"import source\" in a browser build",
                    "\"import source\" becomes a top-level await. Use import.source() instead");
            }
        }
    }
}
