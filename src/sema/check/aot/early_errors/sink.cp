// Source: bun-v1.5.0 src/sema/check/aot/early_errors/sink.rs | Eco: standalone

pub type FileId = u32;
pub type Node = u32;

pub struct FileSpan {
    file: FileId,
    start: u32,
    end: u32,
}

pub enum DiagnosticClass: u8 {
    Normal,
    EarlyError,
    TypeScriptGrammar,
}

pub struct Arg {
    tag: u8 = 0,
    val: u64 = 0,
}

pub struct Reported {
    at: FileSpan,
    code: u32,
    diag_class: DiagnosticClass = .Normal,
}

pub type U32Opt = u32?;

pub struct EarlyErrorSink {
    ctx: *!? = null,
    has_parse_diagnostics: *const fn (*!?, FileId) bool,
    hir_node: *const fn (*!?, FileId, Node) Node,
    hir_text: *const fn (*!?, FileId) []const u8,
    early_error_class: *const fn (*!?, FileId, Node) DiagnosticClass,
    error_at: *const fn (*!?, FileSpan, u32, []const Arg) *Reported!,
    error_on_node: *const fn (*!?, FileId, Node, u32, []const Arg) *Reported!,
    start_of_token_before: *const fn ([]const u8, u32, []const u8) U32Opt,
    skip_trivia: *const fn ([]const u8, usize) usize,

    fn early_error_at(*_, at: FileSpan, code: u32, args: []const Arg): *Reported! {
        return _.error_with_class(at, code, args, .EarlyError);
    }

    fn early_grammar_error_at(*_, at: FileSpan, code: u32, args: []const Arg): bool {
        if (_.has_parse_diagnostics(_.ctx, at.file)) return false;
        * = _.early_error_at(at, code, args);
        return true;
    }

    fn early_error_on_node(*_, file: FileId, node: Node, code: u32, args: []const Arg): *Reported! {
        const resolved = _.hir_node(_.ctx, file, node);
        const diag_class = _.early_error_class(_.ctx, file, resolved);
        const reported = _.error_on_node(_.ctx, file, node, code, args);
        unsafe { reported.diag_class = diag_class; }
        return reported;
    }

    fn early_grammar_error_on_node(*_, file: FileId, node: Node, code: u32, args: []const Arg): bool {
        const is_reported = !_.has_parse_diagnostics(_.ctx, file);
        if (is_reported) {
            * = _.early_error_on_node(file, node, code, args);
        }
        return is_reported;
    }

    fn early_grammar_error_on_token_before(*_, file: FileId, position: u32, token: []const u8, code: u32): bool {
        const text = _.hir_text(_.ctx, file);
        if (start := _.start_of_token_before(text, position, token)) {
            let empty_args: [0]Arg = undefined;
            const span = FileSpan{ file: file, start: start, end: start + u32(token.len) };
            return _.early_grammar_error_at(span, code, empty_args[0..0]);
        }
        return false;
    }

    fn early_grammar_error_on_token_after(*_, file: FileId, end: u32, token: u8, code: u32): bool {
        const text = _.hir_text(_.ctx, file);
        const start = u32(_.skip_trivia(text, usize(end)));
        const idx = usize(start);
        if (idx >= text.len || text[idx] != token) return false;
        let empty_args: [0]Arg = undefined;
        const span = FileSpan{ file: file, start: start, end: start + 1 };
        return _.early_grammar_error_at(span, code, empty_args[0..0]);
    }

    fn error_with_class(*_, at: FileSpan, code: u32, args: []const Arg, diag_class: DiagnosticClass): *Reported! {
        const reported = _.error_at(_.ctx, at, code, args);
        unsafe { reported.diag_class = diag_class; }
        return reported;
    }
}
