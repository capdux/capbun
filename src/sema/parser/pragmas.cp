// Source: bun-v1.5.0 src/sema/parser/pragmas.rs | Eco: standalone

pub type Atom = u32;
pub struct TextRange { start: u32, end: u32 }
pub struct ByteRange { beg: usize, end: usize }
pub struct CommentMark { kind: u8, start: u32, end: u32 }

pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx, Other }
pub enum DiagnosticKind: u8 { Error, Warning, Suggestion }
pub enum ReferenceKind: u8 { Types, Lib, Path }
pub enum ResolutionMode: u8 { None, Import, Require }
pub union(enum) FileKind { Code: ScriptKind, Other }
pub union(enum) JsxRuntimePragma { Classic, Automatic: bool? }

pub struct JsxPragmas {
    factory: Atom = 0, fragment_factory: Atom = 0, import_source: Atom = 0,
    runtime: JsxRuntimePragma? = null,
}
pub struct ReferenceEntry { kind: ReferenceKind, value: Atom, pos: u32, mode: ResolutionMode }
pub struct Diagnostic { kind: DiagnosticKind, start: u32, end: u32, code: u32 }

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
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct Interner {
    ctx: *!? = null,
    intern_fn: *const fn (*!?, []const u8) Atom,
    fn intern(*_, bytes: []const u8): Atom { return _.intern_fn(_.ctx, bytes); }
}

pub struct CodePragmasHook {
    ctx: *!? = null,
    code_jsx_pragmas: *const fn (*!?, []const u8, *FileBuilder, *Interner) JsxPragmas,
}

pub struct FileBuilder {
    kind: FileKind,
    check_directive: bool? = null,
    jsx_pragmas: JsxPragmas = JsxPragmas{},
    references: VecBuf<ReferenceEntry> = VecBuf<ReferenceEntry>{},
    diagnostics: VecBuf<Diagnostic> = VecBuf<Diagnostic>{},

    static fn init(kind: FileKind): FileBuilder { return FileBuilder{ kind: kind }; }
    fn has_jsx(): bool {
        return switch (_.kind) { .Code => |sk| sk == .Jsx || sk == .Tsx, .Other => false };
    }
}

pub fn process_pragmas_into_fields(
    text: []const u8,
    leading: []const TextRange,
    error_kind: DiagnosticKind?,
    compiles: bool,
    intern: *Interner,
    code_hook: CodePragmasHook?,
    file: *FileBuilder,
): bool {
    const has_jsx = file.has_jsx();
    for (range of leading) {
        const start = range.start as usize;
        const end = range.end as usize;
        if (start > end || end > text.len) continue;
        const comment = text[start..end];
        if (comment.len >= 2 && comment[0] == '/' && comment[1] == '/') {
            if (!single_line_pragma(comment, start, error_kind, intern, file)) return false;
        } else if (comment.len >= 2 && comment[0] == '/' && comment[1] == '*' && has_jsx && !compiles) {
            multi_line_pragmas(comment, intern, *file.jsx_pragmas);
        }
    }
    if (has_jsx && compiles) {
        if (hook := code_hook) file.jsx_pragmas = hook.code_jsx_pragmas(hook.ctx, text, file, intern);
    }
    return true;
}

fn single_line_pragma(
    text: []const u8,
    comment_pos: usize,
    error_kind: DiagnosticKind?,
    intern: *Interner,
    file: *FileBuilder,
): bool {
    let pos: usize = 2;
    const triple_slash = pos < text.len && text[pos] == '/';
    if (triple_slash) pos += 1;
    pos = skip_spaces_and_tabs(text, pos);
    if (pos < text.len && text[pos] == '@') {
        const name = extract_name(text, pos + 1);
        if (eq_ignore_ascii_case(name, "ts-check")) file.check_directive = true;
        else if (eq_ignore_ascii_case(name, "ts-nocheck")) file.check_directive = false;
        return true;
    }
    if (!triple_slash || pos >= text.len || text[pos] != '<'
        || !eq_ignore_ascii_case(extract_name(text, pos + 1), "reference")) return true;
    pos += 10;
    const names: [5][]const u8 = [ "types", "lib", "path", "resolution-mode", "no-default-lib" ];
    let args: [5]ByteRange? = [ null, null, null, null, null ];
    while (true) {
        pos = skip_spaces_and_tabs(text, pos);
        const name = extract_name(text, pos);
        if (name.len == 0) break;
        pos = skip_spaces_and_tabs(text, pos + name.len);
        if (pos >= text.len || text[pos] != '=') break;
        pos = skip_spaces_and_tabs(text, pos + 1);
        const val = extract_quoted_string(text, pos) ?? break;
        let idx: usize = 0;
        while (idx < names.len) : (idx += 1) {
            if (eq_ignore_ascii_case(name, names[idx])) {
                args[idx] = ByteRange{ beg: pos + 1, end: pos + 1 + val.len };
                break;
            }
        }
        pos += val.len + 2;
    }
    if (ndl := args[4]) { if (std.mem.eql(u8, text[ndl.beg..ndl.end], "true")) return true; }
    let kind: ReferenceKind = .Types;
    let span = ByteRange{ beg: 0, end: 0 };
    if (t := args[0]) { kind = .Types; span = t; }
    else if (l := args[1]) { kind = .Lib; span = l; }
    else if (p := args[2]) { kind = .Path; span = p; }
    else return report(file, error_kind, TextRange{ start: comment_pos as u32, end: (comment_pos + text.len) as u32 }, 1084);
    let mode: ResolutionMode = .None;
    if (kind == .Types) {
        if (rm := args[3]) {
            const slice = text[rm.beg..rm.end];
            if (std.mem.eql(u8, slice, "import")) mode = .Import;
            else if (std.mem.eql(u8, slice, "require")) mode = .Require;
            else {
                const at = TextRange{ start: (comment_pos + rm.beg) as u32, end: (comment_pos + rm.end) as u32 };
                if (!report(file, error_kind, at, 1453)) return false;
            }
        }
    }
    file.references.push(ReferenceEntry{
        kind: kind, value: intern.intern(text[span.beg..span.end]),
        pos: (comment_pos + span.beg) as u32, mode: mode,
    });
    return true;
}

fn report(file: *FileBuilder, error_kind: DiagnosticKind?, at: TextRange, code: u32): bool {
    if (kind := error_kind) {
        file.diagnostics.push(Diagnostic{ kind: kind, start: at.start, end: at.end, code: code });
        return true;
    }
    return false;
}

fn multi_line_pragmas(text_raw: []const u8, intern: *Interner, pragmas: *JsxPragmas) {
    let text = text_raw;
    if (text.len >= 2 && text[text.len - 2] == '*' && text[text.len - 1] == '/') text = text[0..text.len - 2];
    let pos: usize = 2;
    while (pos < text.len) {
        const found = index_of_byte(text[pos..], '@') ?? break;
        pos += found;
        const name_end = skip_non_whitespace(text, pos + 1);
        if (name_end == pos + 1) { pos += 1; continue; }
        const name = text[pos + 1..name_end];
        const arg_start = skip_spaces_and_tabs(text, name_end);
        const argument = text[arg_start..skip_non_whitespace(text, arg_start)];
        if (argument.len > 0) {
            if (eq_ignore_ascii_case(name, "jsx")) pragmas.factory = intern.intern(argument);
            else if (eq_ignore_ascii_case(name, "jsxFrag")) pragmas.fragment_factory = intern.intern(argument);
            else if (eq_ignore_ascii_case(name, "jsxImportSource")) pragmas.import_source = intern.intern(argument);
            else if (eq_ignore_ascii_case(name, "jsxRuntime")) {
                if (std.mem.eql(u8, argument, "classic")) pragmas.runtime = .Classic;
                else if (std.mem.eql(u8, argument, "automatic")) pragmas.runtime = .{ Automatic: null };
                else pragmas.runtime = null;
            }
        }
        pos = line_end_pos(text, pos);
    }
}

fn skip_spaces_and_tabs(text: []const u8, start: usize): usize {
    let pos = start;
    while (pos < text.len && (text[pos] == ' ' || text[pos] == '\t')) pos += 1;
    return pos;
}

fn skip_non_whitespace(text: []const u8, start: usize): usize {
    let pos = start;
    while (pos < text.len && text[pos] != ' ' && text[pos] != '\t' && text[pos] != '\r' && text[pos] != '\n') pos += 1;
    return pos;
}

fn line_end_pos(text: []const u8, start: usize): usize {
    let at = start;
    while (at < text.len) : (at += 1) {
        const b = text[at];
        if (b == '\n' || b == '\r') return at;
        if (b == 0xE2 && at + 2 < text.len && text[at + 1] == 0x80 && (text[at + 2] == 0xA8 || text[at + 2] == 0xA9)) return at;
    }
    return text.len;
}

fn extract_name(text: []const u8, pos: usize): []const u8 {
    if (pos >= text.len) return "";
    let end = pos;
    while (end < text.len) : (end += 1) {
        const c = text[end];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-')) break;
    }
    return text[pos..end];
}

fn extract_quoted_string(text: []const u8, pos: usize): ([]const u8)? {
    if (pos >= text.len) return null;
    const quote = text[pos];
    if (quote != '\'' && quote != '"') return null;
    const rest = text[pos + 1..];
    if (end := index_of_byte(rest, quote)) return rest[0..end];
    return null;
}

fn index_of_byte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) { if (haystack[i] == needle) return i; }
    return null;
}

fn eq_ignore_ascii_case(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}
