// Source: bun-v1.5.0 src/sema/check/aot/early_errors/report.rs | Eco: standalone

pub type FileId = u32;
pub enum DiagnosticClass: u8 { Normal, EarlyError, TypeScriptGrammar }
pub enum Requested: u8 { EarlyErrors, All, Syntactic, Types, Declaration }
pub enum DiagnosticKind: u8 { Grammar, Checker }
pub enum FileKind: u8 { Script, Module, Declaration, Json }
pub struct Reported { file: FileId = 0, start: u32 = 0, code: u32 = 0, diag_class: DiagnosticClass = .Normal }
pub struct FirstEarlyError { text: []const u8, start: u32 }
pub type ReportedOpt = Reported?;

pub struct ReportedList {
    ptr: ([*]Reported!)? = null,
    len: usize = 0,
    cap: usize = 0,
    fn slice(): []const Reported {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]Reported = undefined;
        return empty[0..0];
    }
    fn push(*_, item: Reported) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Reported, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap = m.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn split_off(*_, at: usize): ReportedList {
        let out = ReportedList{};
        const cur = _.slice();
        let i: usize = at;
        while (i < cur.len) : (i += 1) out.push(cur[i]);
        _.len = at;
        return out;
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct EarlyErrorReporter {
    ctx: *!? = null,
    expected: Requested = .All,
    has_ambient_context: bool = false,
    reparsed_for_await: bool = false,
    file_with_early_error: FileId? = null,
    first_early_error_text: []const u8 = "",
    first_early_error_start: u32 = 0,
    reported: ReportedList = ReportedList{},
    is_in_compile_build: *const fn (*!?, FileId) bool,
    file_kind: *const fn (*!?, FileId) FileKind,
    has_ambient_modifier: *const fn (*!?, FileId) bool,
    has_parse_diagnostics: *const fn (*!?, FileId) bool,
    report_hir_diagnostics: *const fn (*!?, FileId, DiagnosticKind),
    check_early_errors: *const fn (*!?, FileId),
    is_in_jsdoc: *const fn (*!?, FileId, u32) bool,
    has_copied_factories: *const fn (*!?, FileId) bool,
    is_in_copied_factory: *const fn (*!?, FileId, u32) bool,
    has_known_evaluations: *const fn (*!?, FileId) bool,
    written_text_end: *const fn (*!?, FileId) u32,
    record_eval_early_error: *const fn (*!?, FileId, u32),
    format_first_message: *const fn (*!?, Reported) []const u8,
    settle_diagnostic: *const fn (*!?, Reported) ReportedOpt,
    fn reports_early_errors_alone(file: FileId): bool {
        return switch (_.expected) {
            .EarlyErrors, .All => _.is_in_compile_build(_.ctx, file),
            .Syntactic, .Types, .Declaration => false,
        };
    }
    fn prepare_grammar_checks(*_, file: FileId) {
        _.has_ambient_context = _.file_kind(_.ctx, file) == .Declaration || _.has_ambient_modifier(_.ctx, file);
        _.reparsed_for_await = false;
    }
    fn find_early_errors(*_, file: FileId, keeps_grammar: bool): ReportedList {
        const start_idx = _.reported.len;
        if (!_.has_parse_diagnostics(_.ctx, file)) _.report_hir_diagnostics(_.ctx, file, .Grammar);
        _.report_hir_diagnostics(_.ctx, file, .Checker);
        let from_parser = _.reported.len - start_idx;
        _.check_early_errors(_.ctx, file);
        const raw = _.reported.split_off(start_idx);
        const has_copied = _.has_copied_factories(_.ctx, file);
        const has_evals = _.has_known_evaluations(_.ctx, file);
        const end = if (has_evals) _.written_text_end(_.ctx, file) else 0xFFFF_FFFF;
        let found = ReportedList{};
        let first_opt: Reported? = null;
        for (d of raw.slice()) {
            const is_from_parser = from_parser > 0;
            if (from_parser > 0) from_parser -= 1;
            const is_kept = switch (d.diag_class) {
                .EarlyError => true,
                .TypeScriptGrammar => keeps_grammar && is_from_parser,
                .Normal => false,
            };
            if (d.file != file || !is_kept || _.is_in_jsdoc(_.ctx, file, d.start)) continue;
            if (has_copied && _.is_in_copied_factory(_.ctx, file, d.start)) continue;
            if (has_evals && d.start > end) { _.record_eval_early_error(_.ctx, file, d.start); continue; }
            if (d.diag_class == .EarlyError) {
                if (best := first_opt) {
                    if (d.start < best.start || (d.start == best.start && d.code < best.code)) first_opt = d;
                } else first_opt = d;
            }
            found.push(d);
        }
        if (first := first_opt) {
            _.file_with_early_error = file;
            _.first_early_error_text = _.format_first_message(_.ctx, first);
            _.first_early_error_start = first.start;
        }
        return found;
    }
    fn found_early_error(file: FileId): bool {
        if (f := _.file_with_early_error) return f == file;
        return false;
    }
    fn first_early_error(file: FileId): FirstEarlyError? {
        if (!_.found_early_error(file)) return null;
        return FirstEarlyError{ text: _.first_early_error_text, start: _.first_early_error_start };
    }
    fn early_errors_of_unchecked_file(*_, file: FileId): ReportedList {
        if (_.file_kind(_.ctx, file) == .Json || !_.reports_early_errors_alone(file)) return ReportedList{};
        _.prepare_grammar_checks(file);
        const found = _.find_early_errors(file, true);
        let settled = ReportedList{};
        for (d of found.slice()) { if (s := _.settle_diagnostic(_.ctx, d)) settled.push(s); }
        return settled;
    }
    fn report_early_errors(*_, file: FileId) {
        if (!_.is_in_compile_build(_.ctx, file)) return;
        const found = _.find_early_errors(file, false);
        for (d of found.slice()) _.reported.push(d);
    }
    fn is_unconditional_error(d: Reported): bool {
        return d.diag_class == .EarlyError && _.is_in_compile_build(_.ctx, d.file);
    }
}
