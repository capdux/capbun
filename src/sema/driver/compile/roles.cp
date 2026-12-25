// Source: bun-v1.5.0 src/sema/driver/compile/roles.rs | Eco: standalone
//! Decides per-file verification roles (`Checked` vs `Inferred`) and demotions.

pub type FileId = u32;
pub const ROLE_ROUNDS: u32 = 0;
pub enum FileRole: u8 { Checked, Inferred }
pub enum FileOrigin: u8 { Source, EvaluatedText, Declaration, Other }
pub enum Effect: u8 { WithdrawsTrust, StopsBuild, Warns, Dropped, InternalError }
pub enum DemotionCause: u8 { UnverifiedTypes, EarlyError }
pub struct Demotion { file: FileId, cause: DemotionCause }
pub struct BuildDiagnostic { file: FileId?, effect: Effect }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined; return empty[0..0];
    }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn get(idx: usize): T { return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, item: T) { unsafe { _.ptr.?[idx] = item; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct QueueReport { diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{}, incomplete: VecBuf<FileId> = VecBuf<FileId>{} }
pub struct RoleDecision {
    roles: VecBuf<FileRole> = VecBuf<FileRole>{}, demoted: VecBuf<Demotion> = VecBuf<Demotion>{},
    checked: VecBuf<FileId> = VecBuf<FileId>{}, diagnostics: VecBuf<BuildDiagnostic> = VecBuf<BuildDiagnostic>{},
    incomplete: VecBuf<FileId> = VecBuf<FileId>{},
}

pub struct ProgramView {
    ctx: *!? = null, module_count: usize = 0,
    role_fn: *const fn (*!?, FileId) FileRole, origin_fn: *const fn (*!?, FileId) FileOrigin,
    can_lose_trust_fn: *const fn (FileOrigin) bool, compiled_files_fn: *const fn (*!?) []const FileId,
    left_out_contains_fn: *const fn (*!?, FileId) bool, rank_of_file_fn: *const fn (*!?, FileId) u32,
    check_directive_fn: *const fn (*!?, FileId) bool?, needs_another_program_fn: *const fn (*!?, FileId) bool,
    is_aot_source_fn: *const fn (*!?, FileId) bool,
    run_queue_fn: *const fn (*!?, []const FileId, u32) QueueReport,
    apply_effects_fn: *const fn (*!?, []const BuildDiagnostic) VecBuf<BuildDiagnostic>,
}

fn sort_ids_asc(buf: *VecBuf<FileId>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = buf.get(i);
        let j = i;
        while (j > 0 && buf.get(j - 1) > key) : (j -= 1) buf.set(j, buf.get(j - 1));
        buf.set(j, key);
    }
}

fn sort_ids_by_rank(buf: *VecBuf<FileId>, ctx: *!?, rank_fn: *const fn (*!?, FileId) u32) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = buf.get(i);
        const key_rank = rank_fn(ctx, key);
        let j = i;
        while (j > 0 && rank_fn(ctx, buf.get(j - 1)) > key_rank) : (j -= 1) buf.set(j, buf.get(j - 1));
        buf.set(j, key);
    }
}

fn sort_demotions_by_file(buf: *VecBuf<Demotion>) {
    let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        const key = buf.get(i);
        let j = i;
        while (j > 0 && buf.get(j - 1).file > key.file) : (j -= 1) buf.set(j, buf.get(j - 1));
        buf.set(j, key);
    }
}

fn dedup_demotions_by_file(buf: *VecBuf<Demotion>) {
    if (buf.len <= 1) return;
    let out: usize = 1; let i: usize = 1;
    while (i < buf.len) : (i += 1) {
        if (buf.get(i).file != buf.get(out - 1).file) { buf.set(out, buf.get(i)); out += 1; }
    }
    buf.len = out;
}

pub fn decide_roles(prog: *ProgramView, files_to_lower: []const FileId): RoleDecision {
    let roles = VecBuf<FileRole>{};
    let idx: usize = 0;
    while (idx < prog.module_count) : (idx += 1) roles.push(prog.role_fn(prog.ctx, idx as FileId));
    let demoted = find_unverified_files(prog);
    for (d of demoted.slice()) roles.set(d.file as usize, .Inferred);
    for (file of prog.compiled_files_fn(prog.ctx)) {
        if (roles.get(file as usize) == .Checked && prog.origin_fn(prog.ctx, file) == .EvaluatedText) {
            roles.set(file as usize, .Inferred);
            demoted.push(Demotion{ file: file, cause: .UnverifiedTypes });
        }
    }
    let candidates = VecBuf<FileId>{};
    for (file of files_to_lower) {
        if (prog.can_lose_trust_fn(prog.origin_fn(prog.ctx, file)) && !prog.left_out_contains_fn(prog.ctx, file)) {
            candidates.push(file);
        }
    }
    if (candidates.len == 0) {
        sort_demotions_by_file(*demoted);
        return RoleDecision{ roles: move roles, demoted: move demoted };
    } else {
        sort_ids_by_rank(*candidates, prog.ctx, prog.rank_of_file_fn);
        let report = prog.run_queue_fn(prog.ctx, candidates.slice(), ROLE_ROUNDS);
        let diagnostics = prog.apply_effects_fn(prog.ctx, report.diagnostics.slice());
        let early = find_files_with_early_errors(diagnostics.slice());
        for (d of early.slice()) { roles.set(d.file as usize, .Inferred); demoted.push(d); }
        let out: usize = 0; let di: usize = 0;
        while (di < diagnostics.len) : (di += 1) {
            const item = diagnostics.get(di);
            if (!withdraws_trust(item)) { diagnostics.set(out, item); out += 1; }
        }
        diagnostics.len = out;
        sort_demotions_by_file(*demoted);
        sort_ids_asc(*candidates);
        return RoleDecision{
            roles: move roles, demoted: move demoted, checked: move candidates,
            diagnostics: move diagnostics, incomplete: move report.incomplete,
        };
    }
}

pub fn keep_verified_roles(prog: *ProgramView, files_to_lower: []const FileId): RoleDecision {
    let roles = VecBuf<FileRole>{};
    let idx: usize = 0;
    while (idx < prog.module_count) : (idx += 1) roles.push(prog.role_fn(prog.ctx, idx as FileId));
    let demoted = find_unverified_files(prog);
    for (d of demoted.slice()) roles.set(d.file as usize, .Inferred);
    sort_demotions_by_file(*demoted);
    let checked = VecBuf<FileId>{};
    for (file of files_to_lower) { if (roles.get(file as usize) == .Checked) checked.push(file); }
    sort_ids_asc(*checked);
    return RoleDecision{ roles: move roles, demoted: move demoted, checked: move checked };
}

pub fn withdraws_trust(reported: BuildDiagnostic): bool {
    return switch (reported.effect) {
        .WithdrawsTrust => true,
        .StopsBuild, .Warns, .Dropped, .InternalError => false,
    };
}

pub fn find_files_with_early_errors(diagnostics: []const BuildDiagnostic): VecBuf<Demotion> {
    let demotions = VecBuf<Demotion>{};
    for (reported of diagnostics) {
        if (withdraws_trust(reported)) {
            if (file := reported.file) demotions.push(Demotion{ file: file, cause: .EarlyError });
        }
    }
    sort_demotions_by_file(*demotions);
    dedup_demotions_by_file(*demotions);
    return move demotions;
}

pub fn find_unverified_files(prog: *ProgramView): VecBuf<Demotion> {
    let demotions = VecBuf<Demotion>{};
    let idx: usize = 0;
    while (idx < prog.module_count) : (idx += 1) {
        const file = idx as FileId;
        if (prog.role_fn(prog.ctx, file) != .Checked) continue;
        const cd_opt = prog.check_directive_fn(prog.ctx, file);
        const dir_false = if (cd_opt != null) !cd_opt.? else false;
        const needs_other = prog.needs_another_program_fn(prog.ctx, file) && !prog.is_aot_source_fn(prog.ctx, file);
        if (dir_false || needs_other) demotions.push(Demotion{ file: file, cause: .UnverifiedTypes });
    }
    return move demotions;
}
