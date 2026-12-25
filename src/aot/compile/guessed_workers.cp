// Source: bun-v1.5.0 src/aot/compile/guessed_workers.rs | Eco: decouple

pub const FileId = u32;
pub const ExprId = u32;

pub enum LeftOutBecause { LiesOutsideRoot, KeptOutByPlugin }
pub enum DiagnosticCode { ExportNotFound, WorkerFileIsRefused, WorkerFileFoundByName, WorkerFilesFoundByName }
pub struct FileExprPair { file: FileId, expr: ExprId }

pub struct NameLeftOut { because: LeftOutBecause, leads_to: []const u8, written_in: []const u8, written_at: u32, name: []const u8 }
pub struct FoundEntryPoint { is_guess: bool, only_matches_pattern: bool, started_at_name: ([]const u8)?, started_at_expr: u32, starts: []const FileExprPair }
pub struct CompiledCodeAnswers { direct_files: []const FileId, computed_files: []const FileId, implied_direct_files: []const FileId, implied_computed_files: []const FileId }
pub struct GuessedFileEntry { file: FileId, places: std.array_list.Managed(FileExprPair), ~init() { _.places.deinit(); } }
pub struct WorkerDiagnostic { code: DiagnosticCode, file: FileId?, expr: ExprId?, message: std.array_list.Managed(u8), ~init() { _.message.deinit(); } }
pub struct FailureInfo { importer: FileId, exporter: FileId?, export_name: ([]const u8)?, is_silent_not_a_program: bool, parse_failure: ([]const u8)?, first_fold_error: ([]const u8)? }
pub struct WorkerProgramView { module_count: usize, entry_points: []const FileId, compiled_files: []const FileId, file_names: []const []const u8, code_answers: []const CompiledCodeAnswers? }

fn is_guess_place(
    place: usize,
    written_entry_point_count: usize,
    found_entry_points: []const FoundEntryPoint,
): bool {
    if (place < written_entry_point_count) return false;
    const found_idx = place - written_entry_point_count;
    if (found_idx >= found_entry_points.len) return false;
    const found = found_entry_points[found_idx];
    return found.is_guess || found.only_matches_pattern;
}

fn compute_reached(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    seeds: []const FileId,
): (std.array_list.Managed(bool))! {
    let is_reached = std.array_list.Managed(bool).init(allocator);
    errdefer is_reached.deinit();
    is_reached.appendNTimes(false, view.module_count)?;
    let stack = std.array_list.Managed(FileId).init(allocator);
    defer stack.deinit();
    stack.appendSlice(seeds)?;
    while (stack.items.len > 0) {
        const file = stack.pop().?;
        if (is_reached.items[file]) continue;
        is_reached.items[file] = true;
        if (ans := view.code_answers[file]) {
            stack.appendSlice(ans.direct_files)?;
            stack.appendSlice(ans.computed_files)?;
            stack.appendSlice(ans.implied_direct_files)?;
            stack.appendSlice(ans.implied_computed_files)?;
        }
    }
    return is_reached;
}

pub fn find_guessed_files(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    written_entry_point_count: usize,
    found_entry_points: []const FoundEntryPoint,
): (std.array_list.Managed(FileId))! {
    let guessed = std.array_list.Managed(FileId).init(allocator);
    defer guessed.deinit();
    let sure = std.array_list.Managed(FileId).init(allocator);
    defer sure.deinit();
    let idx: usize = 0;
    while (idx < view.entry_points.len) : (idx += 1) {
        if (is_guess_place(idx, written_entry_point_count, found_entry_points)) {
            guessed.append(view.entry_points[idx])?;
        } else {
            sure.append(view.entry_points[idx])?;
        }
    }
    let alone = std.array_list.Managed(FileId).init(allocator);
    if (guessed.items.len == 0) return alone;
    errdefer alone.deinit();
    let of_guesses = compute_reached(allocator, view, guessed.items)?;
    defer of_guesses.deinit();
    let of_program = compute_reached(allocator, view, sure.items)?;
    defer of_program.deinit();
    for (file of view.compiled_files) {
        if (of_guesses.items[file] && !of_program.items[file]) alone.append(file)?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(FileId, alone.items, empty_ctx, std.sort.asc(FileId));
    return alone;
}

pub fn find_file_named(view: *const WorkerProgramView, name: []const u8): FileId? {
    for (file of view.compiled_files) {
        if (std.mem.eql(u8, view.file_names[file], name)) return file;
    }
    return null;
}

fn compute_display_path(project_root: []const u8, path: []const u8): []const u8 {
    if (project_root.len > 0 && std.mem.startsWith(u8, path, project_root)) {
        let rest = path[project_root.len..];
        if (rest.len > 0 && (rest[0] == '/' || rest[0] == '\\')) rest = rest[1..];
        return rest;
    }
    return path;
}

pub fn describe_excluded_names(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    project_root: []const u8,
    names: []const NameLeftOut,
): (std.array_list.Managed(u8))! {
    const reasons: [2]LeftOutBecause = [ .LiesOutsideRoot, .KeptOutByPlugin ];
    const begins: [2][]const u8 = [
        ". The build doesn't compile files outside the root directory that the program only names: ",
        ". A plugin keeps out files that the program names: ",
    ];
    const ends: [2][]const u8 = [ ". If a Worker starts from one, add it as an entry point", "" ];
    let said = std.array_list.Managed(u8).init(allocator);
    errdefer said.deinit();
    let ri: usize = 0;
    while (ri < 2) : (ri += 1) {
        let count: usize = 0;
        for (item of names) {
            if (item.because != reasons[ri] || find_file_named(view, item.leads_to) != null) continue;
            const file = find_file_named(view, item.written_in) ?? continue;
            if (count == 0) { said.appendSlice(begins[ri])?; } else { said.appendSlice(", ")?; }
            said.appendSlice(compute_display_path(project_root, item.leads_to))?;
            said.appendSlice(" (named \"")?;
            said.appendSlice(item.name)?;
            said.appendSlice("\" at ")?;
            said.appendSlice(compute_display_path(project_root, view.file_names[file]))?;
            said.appendSlice(")")?;
            count += 1;
        }
        if (count > 0) said.appendSlice(ends[ri])?;
    }
    return said;
}

fn pair_less(_: void, a: FileExprPair, b: FileExprPair): bool {
    if (a.file != b.file) return a.file < b.file;
    return a.expr < b.expr;
}

pub fn find_guessed_names(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    written_entry_point_count: usize,
    found_entry_points: []const FoundEntryPoint,
    files_of_guesses: []const FileId,
): (std.array_list.Managed(GuessedFileEntry))! {
    let entries = std.array_list.Managed(GuessedFileEntry).init(allocator);
    errdefer {
        for (*e of entries.items) e.~init();
        entries.deinit();
    }
    let idx: usize = 0;
    while (idx < found_entry_points.len && written_entry_point_count + idx < view.entry_points.len) : (idx += 1) {
        const file = view.entry_points[written_entry_point_count + idx];
        const found = found_entry_points[idx];
        if (!found.is_guess || std.mem.indexOfScalar(FileId, files_of_guesses, file) == null) continue;
        let places = std.array_list.Managed(FileExprPair).init(allocator);
        errdefer places.deinit();
        places.appendSlice(found.starts)?;
        if (start_name := found.started_at_name) {
            if (start_file := find_file_named(view, start_name)) {
                places.append(FileExprPair{ file: start_file, expr: found.started_at_expr })?;
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(FileExprPair, places.items, empty_ctx, pair_less);
        let write_i: usize = 0;
        for (p of places.items) {
            if (write_i == 0 || places.items[write_i - 1].file != p.file || places.items[write_i - 1].expr != p.expr) {
                places.items[write_i] = p;
                write_i += 1;
            }
        }
        places.items.len = write_i;
        if (places.items.len > 0) {
            entries.append(GuessedFileEntry{ file: file, places: move places })?;
        } else {
            places.deinit();
        }
    }
    return entries;
}

pub fn describe_silent_failure(
    allocator: std.mem.Allocator,
    failure: *const FailureInfo,
): ((std.array_list.Managed(u8))?)! {
    if (name := failure.export_name) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice("Export not found: ")?;
        out.appendSlice(name)?;
        return out;
    }
    if (failure.is_silent_not_a_program) {
        const reason = failure.parse_failure ?? failure.first_fold_error;
        if (msg := reason) {
            let out = std.array_list.Managed(u8).init(allocator);
            errdefer out.deinit();
            out.appendSlice(msg)?;
            return out;
        }
    }
    return null;
}

pub fn refuse_guessed_file(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    project_root: []const u8,
    file: FileId,
    reason: []const u8,
): WorkerDiagnostic! {
    let msg = std.array_list.Managed(u8).init(allocator);
    errdefer msg.deinit();
    msg.appendSlice(compute_display_path(project_root, view.file_names[file]))?;
    msg.appendSlice(": ")?;
    msg.appendSlice(reason)?;
    return WorkerDiagnostic{ code: .WorkerFileIsRefused, file: null, expr: null, message: move msg };
}

pub fn describe_guessed_files(
    allocator: std.mem.Allocator,
    view: *const WorkerProgramView,
    project_root: []const u8,
    entries: []const GuessedFileEntry,
    lists_places: bool,
): (std.array_list.Managed(WorkerDiagnostic))! {
    let diags = std.array_list.Managed(WorkerDiagnostic).init(allocator);
    errdefer {
        for (*d of diags.items) d.~init();
        diags.deinit();
    }
    if (lists_places) {
        for (entry of entries) {
            const name = compute_display_path(project_root, view.file_names[entry.file]);
            for (p of entry.places.items) {
                let msg = std.array_list.Managed(u8).init(allocator);
                errdefer msg.deinit();
                msg.appendSlice(name)?;
                diags.append(WorkerDiagnostic{ code: .WorkerFileFoundByName, file: p.file, expr: p.expr, message: move msg })?;
            }
        }
        return diags;
    }
    if (entries.len == 0) return diags;
    let combined = std.array_list.Managed(u8).init(allocator);
    errdefer combined.deinit();
    let idx: usize = 0;
    while (idx < entries.len) : (idx += 1) {
        if (idx > 0) combined.appendSlice(", ")?;
        const entry = entries[idx];
        combined.appendSlice(compute_display_path(project_root, view.file_names[entry.file]))?;
        combined.appendSlice(" (named at ")?;
        combined.appendSlice(compute_display_path(project_root, view.file_names[entry.places.items[0].file]))?;
        combined.appendSlice(")")?;
    }
    diags.append(WorkerDiagnostic{ code: .WorkerFilesFoundByName, file: null, expr: null, message: move combined })?;
    return diags;
}
