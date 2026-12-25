// Source: bun-v1.5.0 src/sema/parser/pragmas/code_pragmas.rs | Eco: standalone
//! Parses `/* @__PURE__ */` and JSX code pragmas (`@jsx`, `@jsxFrag`, `@jsxRuntime`, `@jsxImportSource`)
//! from source comments while skipping comments nested inside JSX tags.

pub type Atom = u32;
pub const ATOM_NONE: Atom = 0;
const CODE_PRAGMA_NAMES: [4][]const u8 = ["jsx", "jsxFrag", "jsxRuntime", "jsxImportSource"];

pub enum CommentForm: u8 { Line, Block }
pub enum PropKind: u8 { Normal, Spread }
pub struct Comment { form: CommentForm = .Line, pos: u32 = 0, end: u32 = 0, prev_token_end: u32 = 0 }
pub struct JsxAttr { kind: PropKind = .Normal, start: u32 = 0, end: u32 = 0 }
pub struct JsxExprSpan { open: u32 = 0, end: u32 = 0 }
pub struct JsxElement {
    pos: u32 = 0, opening_end: u32 = 0, close_pos: u32 = 0xFFFF_FFFF, end: u32 = 0,
    tag_end: u32 = 0, last_type_arg_end: u32? = null, attrs: []const JsxAttr = [],
}
pub struct FileBuilder {
    comments: []const Comment = [],
    jsx_elements: []const JsxElement = [],
    jsx_expressions: []const JsxExprSpan = [],
}
pub enum JsxRuntimeKind: u8 { None, Classic, Automatic }
pub struct JsxRuntimePragma { kind: JsxRuntimeKind = .None, is_development: bool? = null }
pub struct JsxPragmas {
    runtime: JsxRuntimePragma = JsxRuntimePragma{},
    factory: Atom = ATOM_NONE,
    fragment_factory: Atom = ATOM_NONE,
    import_source: Atom = ATOM_NONE,
}
pub struct PragmaMark { index: usize = 0, argument: []const u8 = "" }
pub union(enum) CommentMark { Pure, Pragma: PragmaMark }
pub const InternFn = *const fn (*!?, []const u8) Atom;

fn isWs(b: u8): bool { return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == 0x0B || b == 0x0C; }
fn isWordChar(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$'; }
fn isAllWs(s: []const u8): bool { for (b of s) { if (!isWs(b)) return false; } return true; }

fn hasPrefixWordBoundary(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len || !std.mem.eql(u8, s[0..prefix.len], prefix)) return false;
    return s.len == prefix.len || !isWordChar(s[prefix.len]);
}

fn lineEndPos(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] == '\n' || s[i] == '\r') return i; }
    return s.len;
}

fn skipTrivia(text: []const u8, pos_in: usize): usize {
    let i = pos_in;
    while (i < text.len && isWs(text[i])) : (i += 1) {}
    return i;
}

pub struct CommentMarkIter {
    rest: []const u8 = "",
    is_block: bool = false,
    is_first_sign: bool = true,

    static fn init(text: []const u8, comment: Comment): CommentMarkIter {
        const is_block = comment.form != .Line;
        const closing: usize = if (is_block) 2 else 0;
        const begin = (comment.pos as usize) + 2;
        const raw_end = comment.end as usize;
        const to = if (raw_end > closing) raw_end - closing else 0;
        const rest = if (begin <= to && to <= text.len) text[begin..to] else "";
        return CommentMarkIter{ rest: rest, is_block: is_block, is_first_sign: true };
    }

    fn next(*_): CommentMark? {
        while (sign := std.mem.indexOfAny(u8, _.rest, "@#")) {
            const may_be_pure = _.is_block || (_.is_first_sign && isAllWs(_.rest[0..sign]));
            _.is_first_sign = false;
            _.rest = _.rest[sign + 1..];
            if (may_be_pure && hasPrefixWordBoundary(_.rest, "__PURE__")) return .Pure;
            let matched: usize? = null;
            let i: usize = 0;
            while (i < CODE_PRAGMA_NAMES.len) : (i += 1) {
                if (hasPrefixWordBoundary(_.rest, CODE_PRAGMA_NAMES[i])) { matched = i; break; }
            }
            if (p_idx := matched) {
                const name_len = CODE_PRAGMA_NAMES[p_idx].len;
                if (arg := codePragmaArgument(_.rest[name_len..])) {
                    _.rest = _.rest[name_len + arg.len..];
                    return CommentMark{ Pragma: PragmaMark{ index: p_idx, argument: arg } };
                }
            } else if (std.mem.startsWith(u8, _.rest, " sourceMappingURL=")) {
                const url = _.rest[" sourceMappingURL=".len..];
                let end: usize = 0;
                while (end < url.len && !isWs(url[end]) && url[end] < 0x80) : (end += 1) {}
                _.rest = url[end..];
            }
        }
        return null;
    }
}

pub fn codePragmaArgument(rest: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start < rest.len && isWs(rest[start])) : (start += 1) {}
    if (start == 0) return null;
    let end = start;
    while (end < rest.len && !isWs(rest[end])) : (end += 1) {}
    const arg = rest[start..end];
    return arg[0..lineEndPos(arg)];
}

pub fn codeFactory(name: []const u8): []const u8 {
    for (b of name) { if (b != '.') return name; }
    return "";
}

fn standsInTag(text: []const u8, file: FileBuilder, comment: Comment): bool {
    if (comment.prev_token_end == 0) return false;
    let best_open: u32 = 0;
    let best_is_tag = false;
    for (jsx of file.jsx_elements) {
        const open_end = if (jsx.opening_end > 0) jsx.opening_end - 1 else 0;
        if (best_open <= jsx.pos && jsx.pos < comment.pos && comment.end <= open_end) { best_open = jsx.pos; best_is_tag = true; }
        if (jsx.close_pos != 0xFFFF_FFFF) {
            const close_end = if (jsx.end > 0) jsx.end - 1 else 0;
            if (best_open <= jsx.close_pos && jsx.close_pos < comment.pos && comment.end <= close_end) { best_open = jsx.close_pos; best_is_tag = true; }
        }
        if (last_end := jsx.last_type_arg_end) {
            const open = skipTrivia(text, jsx.tag_end as usize) as u32;
            let close = skipTrivia(text, last_end as usize);
            while (close < text.len && (text[close] == ')' || text[close] == ',')) close = skipTrivia(text, close + 1);
            const close_u32 = close as u32;
            if (best_open <= open && open < comment.pos && comment.end <= close_u32) { best_open = open; best_is_tag = false; }
        }
        for (attr of jsx.attrs) {
            if (attr.kind == .Spread) {
                const ae = if (attr.end > 0) attr.end - 1 else 0;
                if (best_open <= attr.start && attr.start < comment.pos && comment.end <= ae) { best_open = attr.start; best_is_tag = false; }
            }
        }
    }
    for (span of file.jsx_expressions) {
        const se = if (span.end > 0) span.end - 1 else 0;
        if (best_open <= span.open && span.open < comment.pos && comment.end <= se) { best_open = span.open; best_is_tag = false; }
    }
    return best_is_tag;
}

pub fn codeJsxPragmas(text: []const u8, file: FileBuilder, intern_ctx: *!?, intern: InternFn): JsxPragmas {
    let args: [4][]const u8 = ["", "", "", ""];
    for (comment of file.comments) {
        let is_in_tag: bool? = null;
        let it = CommentMarkIter.init(text, comment);
        while (mark := it.next()) {
            switch (mark) {
                .Pure => continue,
                .Pragma pm => {
                    if (is_in_tag == null) is_in_tag = standsInTag(text, file, comment);
                    if (is_in_tag.?) break;
                    args[pm.index] = pm.argument;
                },
            }
        }
    }
    const rt = args[2];
    let runtime = JsxRuntimePragma{};
    if (std.mem.eql(u8, rt, "classic") || std.mem.eql(u8, rt, "react")) runtime = JsxRuntimePragma{ kind: .Classic };
    else if (std.mem.eql(u8, rt, "automatic")) runtime = JsxRuntimePragma{ kind: .Automatic, is_development: null };
    else if (std.mem.eql(u8, rt, "react-jsx")) runtime = JsxRuntimePragma{ kind: .Automatic, is_development: false };
    else if (std.mem.eql(u8, rt, "react-jsxdev")) runtime = JsxRuntimePragma{ kind: .Automatic, is_development: true };
    const f_name = codeFactory(args[0]);
    const ff_name = codeFactory(args[1]);
    return JsxPragmas{
        runtime: runtime,
        factory: if (f_name.len == 0) ATOM_NONE else intern(intern_ctx, f_name),
        fragment_factory: if (ff_name.len == 0) ATOM_NONE else intern(intern_ctx, ff_name),
        import_source: if (args[3].len == 0) ATOM_NONE else intern(intern_ctx, args[3]),
    };
}
