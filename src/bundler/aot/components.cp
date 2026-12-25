// Source: bun-v1.5.0 src/bundler/aot/components.rs | Eco: decouple
//! Component parsing and `import.meta.glob()` expansion for AOT builds.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

/// Index 0 is the runtime, and the hashbang of index 1 picks the target.
pub const SOURCE_INDEX: u32 = 2;
pub enum Target: u8 { Bun = 0, Browser = 1, Node = 2 }
pub const TARGET: Target = .Bun;
pub enum ParseStep: u8 { Pending = 0, Done = 1, Failed = 2 }
pub enum ImportMetaGlobKind: u8 { LeaveAsWritten = 0, ExpandAndRecord = 1 }

pub struct ExpandedImportMetaGlob {
    pattern: OwnedBytes = OwnedBytes.init(),
    ~init() { _.pattern.~init(); }
}

pub struct ImportMetaGlobMode {
    kind: ImportMetaGlobKind = .LeaveAsWritten,
    recorded: (*OwnedList<ExpandedImportMetaGlob>)? = null,
    static fn leaveAsWritten(): ImportMetaGlobMode { return ImportMetaGlobMode{ kind: .LeaveAsWritten, recorded: null }; }
    static fn expandAndRecord(dst: *OwnedList<ExpandedImportMetaGlob>): ImportMetaGlobMode {
        return ImportMetaGlobMode{ kind: .ExpandAndRecord, recorded: dst };
    }
}

pub struct ComponentFileView {
    module_path: []const u8 = "", module_namespace: []const u8 = "file", contents: []const u8 = "",
    loader: u8 = 0, resolve_dir: ([]const u8)? = null, jsx_factory: []const u8 = "", is_entry_point: bool = false,
}

pub struct WorkerOptions { no_macros: bool = false, inline_entrypoint_import_meta_main: bool = false }
pub struct ComponentLog {
    errors: usize = 0,
    fn hasErrors(): bool { return _.errors > 0; }
}
pub struct BuildContextView {
    bundle_ptr: *!? = null, inline_entrypoint_import_meta_main: bool = false, default_jsx_factory: []const u8 = "",
}

pub struct ParseTaskConfig {
    path: []const u8 = "", namespace: []const u8 = "file", carrier: *!? = null,
    known_target: Target = TARGET, loader: u8 = 0,
    resolve_dir: OwnedBytes = OwnedBytes.init(), jsx_factory: OwnedBytes = OwnedBytes.init(),
    source_index: u32 = SOURCE_INDEX, is_entry_point: bool = false,
    ~init() { _.resolve_dir.~init(); _.jsx_factory.~init(); }
}

/// RAII guard restoring `inline_entrypoint_import_meta_main` on scope exit.
pub struct MainInliningGuard {
    worker: *WorkerOptions!, saved_inlines_main: bool = false,
    ~init() { unsafe { _.worker.inline_entrypoint_import_meta_main = _.saved_inlines_main; } }
}

pub const RunSourceFn = *const fn (*ParseTaskConfig, *WorkerOptions, *ParseStep, *ComponentLog, []const u8, ImportMetaGlobMode) bool;

/// A worker may run an entry point too, so the load folds `import.meta.main` there, not the parser.
pub fn setMainInlining(worker: *WorkerOptions, inlines_main: bool) {
    worker.inline_entrypoint_import_meta_main = inlines_main;
}

pub fn createTask(context: BuildContextView, file: ComponentFileView): ParseTaskConfig {
    let resolve_buf = OwnedBytes.init();
    if (rd := file.resolve_dir) resolve_buf.appendSlice(rd);
    let jsx_buf = OwnedBytes.fromSlice(if (file.jsx_factory.len > 0) file.jsx_factory else context.default_jsx_factory);
    return ParseTaskConfig{
        path: file.module_path, namespace: file.module_namespace, carrier: context.bundle_ptr,
        known_target: TARGET, loader: file.loader,
        resolve_dir: move resolve_buf, jsx_factory: move jsx_buf,
        source_index: SOURCE_INDEX, is_entry_point: file.is_entry_point,
    };
}

fn parseComponent(
    context: BuildContextView, file: ComponentFileView, worker: *WorkerOptions,
    log: *ComponentLog, glob_mode: ImportMetaGlobMode, run_fn: RunSourceFn,
): bool {
    const _guard = MainInliningGuard{
        worker: unsafe { &worker.* },
        saved_inlines_main: context.inline_entrypoint_import_meta_main,
    };
    * = _guard;
    // Load fails the build on a macro import, so nothing is lost by disabling macros here.
    worker.no_macros = true;
    setMainInlining(worker, false);
    let task = createTask(context, file);
    let step: ParseStep = .Pending;
    const ok = run_fn(*task, worker, *step, log, file.contents, glob_mode);
    return ok && !log.hasErrors();
}

/// Parses `file` through `ParseTask`. Returns false if the file has an error.
pub fn compileComponents(
    context: BuildContextView, file: ComponentFileView, worker: *WorkerOptions,
    log: *ComponentLog, run_fn: RunSourceFn,
): bool {
    return parseComponent(context, file, worker, log, ImportMetaGlobMode.leaveAsWritten(), run_fn);
}

/// Every call of `import.meta.glob()` in `file` as a bundle expands it.
pub fn expandGlobs(
    context: BuildContextView, file: ComponentFileView, worker: *WorkerOptions,
    log: *ComponentLog, run_fn: RunSourceFn,
): OwnedList<ExpandedImportMetaGlob> {
    let expanded = OwnedList<ExpandedImportMetaGlob>.init();
    * = parseComponent(context, file, worker, log, ImportMetaGlobMode.expandAndRecord(*expanded), run_fn);
    return move expanded;
}
