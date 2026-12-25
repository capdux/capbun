// Source: bun-v1.5.0 src/bundler/scanned_imports.rs | Eco: decouple
//! What can only be decided about an import once its file is loaded: esbuild's `processScannedFiles`.

import ism from "./input_source_map.cp";
pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub err ScanError { BuildFailed }

pub const INVALID_INDEX: u32 = 0xFFFF_FFFF;
pub enum ImportKind: u8 { Stmt = 0, Require = 1, Dynamic = 2, Url = 3, Other = 4 }
pub enum ImportPhase: u8 { Evaluation = 0, Defer = 1, Source = 2 }
pub enum Format: u8 { Esm = 0, Cjs = 1, Iife = 2, InternalBakeDev = 3 }
pub enum Loader: u8 { Html = 0, Copy = 1, Other = 2 }
pub const RECORD_WAS_UNRESOLVED: u16 = 1 << 0;
pub const RECORD_IS_UNUSED: u16 = 1 << 1;
pub const RECORD_IS_EXTERNAL: u16 = 1 << 2;
pub const FILE_DEPENDS_ON_ATTRIBUTES: u16 = 1 << 0;
pub const FILE_IS_LOADED_BY_PLUGIN: u16 = 1 << 1;

pub struct TextRange { loc: u32 = 0, len: u32 = 0 }
pub struct ImportAttrEntry { key: []const u8 = "", value: []const u8 = "", is_supported: bool = true }
pub struct ImportOfCopy { importer: usize = 0, copied: usize = 0 }
pub struct DiagnosticNote { has_source: bool = false, source_index: usize = 0, range: TextRange = TextRange{}, text: []const u8 = "" }
pub struct SourceInfo { path_text: []const u8 = "", path_pretty: []const u8 = "", ignored_suffix: []const u8 = "", unique_key: []const u8 = "", is_node_module: bool = false }
pub struct FirstSeenImport { seen: bool = false, has_source: bool = false, source_index: usize = 0, range: TextRange = TextRange{}, attributes: ImportAttributes = ImportAttributes{} }

pub struct ImportAttributes {
    entries: []const ImportAttrEntry = "",
    fn isEmpty(): bool { return _.entries.len == 0; }
    fn has(key: []const u8, value: []const u8): bool {
        for (entry of _.entries) { if (std.mem.eql(u8, entry.key, key) && std.mem.eql(u8, entry.value, value)) return true; }
        return false;
    }
}

pub struct ScannedRecord {
    kind: ImportKind = .Stmt, phase: ImportPhase = .Evaluation, flags: u16 = 0, source_index: u32 = INVALID_INDEX,
    original_path: []const u8 = "", path_text: []const u8 = "", is_disabled: bool = false,
    range: TextRange = TextRange{}, attributes: ImportAttributes = ImportAttributes{}, owned_path: OwnedBytes = OwnedBytes.init(),
    fn hasFlag(mask: u16): bool { return (_.flags & mask) != 0; }
    fn setFlag(*_, mask: u16) { _.flags |= mask; }
    ~init() { _.owned_path.~init(); }
}

pub type LogDiagFn = *const fn (*!?, usize, TextRange, []const u8) void;
pub type LogDiagNotesFn = *const fn (*!?, usize, TextRange, []const u8, []const DiagnosticNote) void;
pub type RedundantTypeFn = *const fn (*!?, usize, []const u8) bool;

pub struct DiagnosticSink {
    ctx: *!? = null, has_errors: bool = false,
    add_error_fn: LogDiagFn? = null, add_warning_fn: LogDiagFn? = null, add_error_notes_fn: LogDiagNotesFn? = null,
    fn addError(*_, source_idx: usize, range: TextRange, msg: []const u8) { _.has_errors = true; if (cb := _.add_error_fn) cb(_.ctx, source_idx, range, msg); }
    fn addWarning(*_, source_idx: usize, range: TextRange, msg: []const u8) { if (cb := _.add_warning_fn) cb(_.ctx, source_idx, range, msg); }
    fn addErrorWithNotes(*_, source_idx: usize, range: TextRange, msg: []const u8, notes: []const DiagnosticNote) {
        _.has_errors = true; if (cb := _.add_error_notes_fn) cb(_.ctx, source_idx, range, msg, notes);
    }
}

fn appendQuoted(out: *OwnedBytes, text: []const u8) {
    out.push('"'); for (b of text) { if (b == '"' || b == '\\') out.push('\\'); out.push(b); } out.push('"');
}

/// `import defer * as ns` can be bundled as `import * as ns`.
pub fn needsItsPhase(record: ScannedRecord): bool {
    return switch (record.phase) { .Evaluation => false, .Defer => record.kind == .Dynamic, .Source => true };
}

pub fn reportExplicitPhaseImport(
    sink: *DiagnosticSink, source_idx: usize, source: SourceInfo, record: ScannedRecord, format: Format,
) {
    if (record.phase == .Evaluation) return;
    const phase: []const u8 = if (record.phase == .Defer) "deferred" else "source phase";
    // The printer replaces a statement whose path the `browser` map turns off with an empty object.
    const is_turned_off = record.kind == .Stmt && record.is_disabled && !record.hasFlag(RECORD_WAS_UNRESOLVED);
    let condition: []const u8 = "";
    switch (format) {
        .Esm => {
            if (record.source_index == INVALID_INDEX && !is_turned_off) return;
            if (record.phase == .Source) {
                let msg = OwnedBytes.fromSlice("Cannot import the source of ");
                appendQuoted(*msg, record.original_path);
                msg.appendSlice(" because it does not load as a WebAssembly file");
                sink.addError(source_idx, record.range, msg.slice());
                return;
            }
            condition = "unless they are external";
        },
        .Cjs => { condition = "with the \"cjs\" output format"; },
        .Iife => { condition = "with the \"iife\" output format"; },
        .InternalBakeDev => {
            if (record.phase == .Source) return;
            condition = "in the development server";
        },
    }
    let msg = OwnedBytes.fromSlice("Bundling ");
    msg.appendSlice(phase); msg.appendSlice(" imports is not supported "); msg.appendSlice(condition);
    if (needsItsPhase(record)) {
        sink.addError(source_idx, record.range, msg.slice());
    } else if (!is_turned_off && !source.is_node_module) {
        msg.appendSlice(", so this module is evaluated eagerly");
        sink.addWarning(source_idx, record.range, msg.slice());
    }
}

fn reportUnsupportedAttributes(sink: *DiagnosticSink, source_idx: usize, record: ScannedRecord) {
    for (entry of record.attributes.entries) {
        if (entry.is_supported) continue;
        let msg = OwnedBytes.init();
        if (std.mem.eql(u8, entry.key, "type")) {
            msg.appendSlice("Importing with a type attribute of "); appendQuoted(*msg, entry.value); msg.appendSlice(" is not supported");
        } else {
            msg.appendSlice("Importing with the "); appendQuoted(*msg, entry.key); msg.appendSlice(" attribute is not supported");
        }
        sink.addWarning(source_idx, record.range, msg.slice());
    }
}

pub struct FileRecordList {
    items: OwnedList<ScannedRecord>,
    static fn init(): FileRecordList { return FileRecordList{ items: OwnedList<ScannedRecord>.init() }; }
    ~init() { for (*rec of _.items.sliceMut()) { rec.~init(); } _.items.~init(); }
}

/// Decoupled bundle graph view for scanned-import validation and copy rewriting.
pub struct ScannedGraph {
    format: Format = .Esm,
    sources: OwnedList<SourceInfo>, flags: OwnedList<u16>, loaders: OwnedList<Loader>,
    entry_points: OwnedList<u32>, records_by_file: OwnedList<FileRecordList>,
    imports_of_copies: OwnedList<ImportOfCopy>, dynamic_import_entry_points: OwnedList<u32>,
    redundant_type_ctx: *!? = null, is_redundant_type_fn: RedundantTypeFn? = null,

    static fn init(format: Format): ScannedGraph {
        return ScannedGraph{
            format: format, sources: OwnedList<SourceInfo>.init(), flags: OwnedList<u16>.init(),
            loaders: OwnedList<Loader>.init(), entry_points: OwnedList<u32>.init(),
            records_by_file: OwnedList<FileRecordList>.init(), imports_of_copies: OwnedList<ImportOfCopy>.init(),
            dynamic_import_entry_points: OwnedList<u32>.init(),
        };
    }

    fn isAttrSubset(file: usize, a: ImportAttributes, b: ImportAttributes): bool {
        for (it of a.entries) {
            if (b.has(it.key, it.value)) continue;
            if (std.mem.eql(u8, it.key, "type")) {
                if (check_fn := _.is_redundant_type_fn) { if (check_fn(_.redundant_type_ctx, file, it.value)) continue; }
            }
            return false;
        }
        return true;
    }

    /// The imports of a file share one `onLoad` call, so they have to agree on what it read.
    fn reportConflictingAttributes(sink: *DiagnosticSink) {
        const file_flags = _.flags.slice();
        let any_depends = false;
        for (f of file_flags) { if ((f & FILE_DEPENDS_ON_ATTRIBUTES) != 0) { any_depends = true; break; } }
        if (!any_depends) return;

        let first = OwnedList<FirstSeenImport>.init();
        let fi: usize = 0;
        while (fi < file_flags.len) : (fi += 1) { first.append(FirstSeenImport{}); }
        for (ep of _.entry_points.slice()) {
            const idx = @as(usize, ep);
            if (idx < first.len()) first.sliceMut()[idx] = FirstSeenImport{ seen: true, has_source: false };
        }
        const sources = _.sources.slice();
        const records_all = _.records_by_file.slice();
        let src_idx: usize = 0;
        while (src_idx < sources.len && src_idx < records_all.len) : (src_idx += 1) {
            for (record of records_all[src_idx].items.slice()) {
                const file = @as(usize, record.source_index);
                if (file >= file_flags.len || (file_flags[file] & FILE_DEPENDS_ON_ATTRIBUTES) == 0) continue;
                if (!first.slice()[file].seen) {
                    first.sliceMut()[file] = FirstSeenImport{
                        seen: true, has_source: true, source_index: src_idx, range: record.range, attributes: record.attributes,
                    };
                    continue;
                }
                const prev = first.slice()[file];
                if (_.isAttrSubset(file, prev.attributes, record.attributes)
                    && _.isAttrSubset(file, record.attributes, prev.attributes)) continue;
                const place: []const u8 = if (prev.has_source) "It is also imported here" else "It is also an entry point";
                const advice: []const u8 = "To load it twice, return a \"suffix\" or a \"namespace\" from onResolve";
                const notes: [2]DiagnosticNote = [
                    DiagnosticNote{ has_source: prev.has_source, source_index: prev.source_index, range: prev.range, text: place },
                    DiagnosticNote{ has_source: false, source_index: 0, range: TextRange{}, text: advice },
                ];
                let msg = OwnedBytes.fromSlice("An onLoad plugin reads the import attributes of ");
                appendQuoted(*msg, sources[file].path_pretty);
                msg.appendSlice(", but they differ between its imports");
                sink.addErrorWithNotes(src_idx, record.range, msg.slice(), notes[0..2]);
            }
        }
    }

    fn validateImports(reachable: []const u32, sink: *DiagnosticSink)!ScanError {
        const sources = _.sources.slice();
        const file_flags = _.flags.slice();
        const records_all = _.records_by_file.slice();
        for (imp_u32 of reachable) {
            const importer = @as(usize, imp_u32);
            if (importer >= sources.len || importer >= records_all.len) continue;
            for (record of records_all[importer].items.slice()) {
                if (!record.hasFlag(RECORD_IS_UNUSED)) reportExplicitPhaseImport(sink, importer, sources[importer], record, _.format);
                // A plugin, or whatever loads an external file, gives the attributes its own meaning.
                const target = @as(usize, record.source_index);
                if (!record.attributes.isEmpty() && target < file_flags.len
                    && (file_flags[target] & FILE_IS_LOADED_BY_PLUGIN) == 0 && !sources[importer].is_node_module)
                {
                    reportUnsupportedAttributes(sink, importer, record);
                }
            }
        }
        if (sink.has_errors) return error.BuildFailed;
    }

    /// An import of a file with the "copy" loader is an external import of the copy.
    fn pointImportsAtCopiedFiles(*_, reachable: []const u32) {
        const loaders = _.loaders.slice();
        let has_copy = false;
        for (l of loaders) { if (l == .Copy) { has_copy = true; break; } }
        if (!has_copy) return;

        const sources = _.sources.slice();
        for (imp_u32 of reachable) {
            const importer = @as(usize, imp_u32);
            // HTML and `url()` print the path of any asset.
            if (importer >= loaders.len || loaders[importer] == .Html || importer >= _.records_by_file.len()) continue;
            for (*record of _.records_by_file.sliceMut()[importer].items.sliceMut()) {
                const copied = @as(usize, record.source_index);
                if (copied >= loaders.len || loaders[copied] != .Copy || record.kind == .Url) continue;
                _.imports_of_copies.append(ImportOfCopy{ importer: importer, copied: copied });
                _.swapRemoveDynamicEntry(record.source_index);
                let url = OwnedBytes.fromSlice(sources[copied].unique_key);
                url.appendSlice(sources[copied].ignored_suffix);
                record.owned_path.~init();
                record.owned_path = move url;
                record.path_text = record.owned_path.slice();
                record.source_index = INVALID_INDEX;
                record.setFlag(RECORD_IS_EXTERNAL);
            }
        }
    }

    fn swapRemoveDynamicEntry(*_, target: u32) {
        let items = _.dynamic_import_entry_points.sliceMut();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i] == target) { items[i] = items[items.len - 1]; * = _.dynamic_import_entry_points.pop(); return; }
        }
    }

    ~init() {
        for (*list of _.records_by_file.sliceMut()) { list.~init(); }
        _.records_by_file.~init(); _.sources.~init(); _.flags.~init(); _.loaders.~init();
        _.entry_points.~init(); _.imports_of_copies.~init(); _.dynamic_import_entry_points.~init();
    }
}
