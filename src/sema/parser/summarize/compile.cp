// Source: bun-v1.5.0 src/sema/parser/summarize/compile.rs | Eco: standalone
//! Compile-mode parser entry points and settings construction.

pub const ExprId = u32;

pub enum ScriptKind: u8 {
    js,
    jsx,
    ts,
    tsx,
    dts,
    json,
    unknown,

    fn isJavascript(): bool {
        return _ == .js || _ == .jsx;
    }

    static fn fromFileName(path: []const u8): ScriptKind? {
        if (std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts")) {
            return .dts;
        }
        if (std.mem.endsWith(u8, path, ".tsx")) return .tsx;
        if (std.mem.endsWith(u8, path, ".ts") || std.mem.endsWith(u8, path, ".mts") || std.mem.endsWith(u8, path, ".cts")) {
            return .ts;
        }
        if (std.mem.endsWith(u8, path, ".jsx")) return .jsx;
        if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".cjs")) {
            return .js;
        }
        if (std.mem.endsWith(u8, path, ".json")) return .json;
        return null;
    }
}

pub enum JsDocComments: u8 {
    none,
    all,
    ts_only,
}

pub enum DiagnosticClass: u8 {
    early_error,
    syntax_error,
    semantic_error,
}

pub struct Diagnostic {
    diag_class: DiagnosticClass = .syntax_error,
}

pub struct FileBuilder {
    text: []const u8 = "",
    diagnostics: []const Diagnostic = [],
}

pub struct Dialect {
    ecmascript: bool = false,
}

pub struct CompileSettings {
    accepts_legacy_octal: bool = false,
    ignores_pure_comments: bool = false,
}

pub struct CompileParseOptions {
    path: []const u8,
    script_kind: ScriptKind? = null,
    experimental_decorators: bool = false,
    every_file_is_a_module: bool = false,
    jsdoc: JsDocComments = .none,
    /// The octal forms of JavaScript are accepted in TypeScript, as `bun run` does.
    accepts_legacy_octal: bool = false,
    ignores_pure_comments: bool = false,
}

pub struct ParseSettings {
    dialect: Dialect = Dialect{},
    path: []const u8 = "",
    script_kind: ScriptKind? = null,
    experimental_decorators: bool = false,
    every_file_is_a_module: bool = false,
    jsdoc: JsDocComments = .none,
    attach_comments: bool = false,
    is_before_typescript_7_1: bool = false,
    compile: CompileSettings? = null,
    reads_as_bun_run: bool = false,
    skips_function_blocks: bool = false,
    reads_module_statements_alone: bool = false,
    end_of_head: usize? = null,
    drops_comments: bool = false,
    may_use_helpers: bool = false,
}

pub struct AppendedExpression {
    start: usize,
    end: usize,
}

pub struct ExprPair {
    first: ExprId,
    expr: ExprId,
}

pub struct AppendedResult {
    file: FileBuilder,
    ptr: ([*]ExprPair?)? = null,
    len_val: usize = 0,

    fn slice(): []const ExprPair? {
        if (_.len_val == 0) {
            let empty: [0]ExprPair? = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        let empty: [0]ExprPair? = undefined;
        return empty[0..0];
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.len_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct ScratchSlot {
    raw: *!? = null,
}

pub struct CompileMemory {
    arena: *!,
    session: *!,
}

pub struct ParsedFile {
    raw: *!? = null,
}

pub const RunAppendedFn = *const fn ([]const u8, FileBuilder, []const AppendedExpression, *const void!, *ScratchSlot, *const void!) AppendedResult;
pub const ParseIntoArenaFn = *const fn (*ScratchSlot, ParseSettings, CompileMemory, []const u8, *const void!) ParsedFile;

pub fn hasReportedError(file: FileBuilder, compiles: bool): bool {
    if (!compiles) return file.diagnostics.len > 0;
    for (diag of file.diagnostics) {
        if (diag.diag_class == .early_error) return true;
    }
    return false;
}

/// Builds `ParseSettings` for `parse_for_compile_in`.
pub fn buildCompileParseSettings(options: CompileParseOptions): ParseSettings {
    const sk = options.script_kind ?? ScriptKind.fromFileName(options.path);
    const is_js = if (k := sk) k.isJavascript() else false;
    return ParseSettings{
        dialect: Dialect{ ecmascript: is_js },
        path: options.path,
        script_kind: options.script_kind,
        experimental_decorators: options.experimental_decorators,
        every_file_is_a_module: options.every_file_is_a_module,
        jsdoc: options.jsdoc,
        attach_comments: false,
        is_before_typescript_7_1: false,
        compile: CompileSettings{
            accepts_legacy_octal: options.accepts_legacy_octal,
            ignores_pure_comments: options.ignores_pure_comments,
        },
        reads_as_bun_run: true,
        skips_function_blocks: false,
        reads_module_statements_alone: false,
        end_of_head: null,
        drops_comments: false,
        may_use_helpers: false,
    };
}

/// Parses `expressions` in the text of `file`, adding their nodes to `file`.
pub fn parseAppendedExpressions(
    move file: FileBuilder,
    expressions: []const AppendedExpression,
    atoms: *const void!,
    accepts: *const void!,
    scratch: *ScratchSlot,
    run_appended: RunAppendedFn,
): AppendedResult {
    const text = file.text;
    return run_appended(text, file, expressions, atoms, scratch, accepts);
}

pub fn parseForCompile(
    arena: *!,
    session: *!,
    options: CompileParseOptions,
    text: []const u8,
    atoms: *const void!,
    scratch: *ScratchSlot,
    parse_into_arena: ParseIntoArenaFn,
): ParsedFile {
    const mem = CompileMemory{ arena: arena, session: session };
    return parseForCompileIn(mem, options, text, atoms, scratch, parse_into_arena);
}

pub fn parseForCompileIn(
    memory: CompileMemory,
    options: CompileParseOptions,
    text: []const u8,
    atoms: *const void!,
    scratch: *ScratchSlot,
    parse_into_arena: ParseIntoArenaFn,
): ParsedFile {
    const how = buildCompileParseSettings(options);
    return parse_into_arena(scratch, how, memory, text, atoms);
}
