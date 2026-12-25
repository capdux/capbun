// Source: bun-v1.5.0 src/aot/lower/quoted_source.rs | Eco: decouple

pub import functions from "./quoted_source/functions.cp";
pub import jsx from "./quoted_source/jsx.cp";

import context_mod from "./context.cp";
import expression_mod from "./expression.cp";
import ir_generated from "../ir/generated.cp";
import load_hoisted from "../load/hoisted_mocks.cp";
import load_host from "../load/host.cp";
import load_objects from "../load/objects_created_below.cp";
import load_test_names from "../load/test_runner_names.cp";
import modules_mod from "../modules/mod.cp";

pub const PrintedFunctions = functions.PrintedFunctions;
pub const WholeFunctions = functions.WholeFunctions;
pub const QuotedSource = ir_generated.QuotedSource;
pub const SourceKind = load_host.SourceKind;
pub const ImportBinding = modules_mod.ImportBinding;

pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;

pub const ATOM_NONE: Atom = std.math.maxInt(u32);
pub const USIZE_MAX: usize = std.math.maxInt(usize);

/// Pair of byte offsets `(start, end)` inside the quoted source buffer.
pub struct TextSpan {
    start: u32,
    end: u32,
}

/// Cached single-line byte boundaries `(from, line_break)` for fast line checks.
pub struct LineCache {
    @"from": usize,
    line_break: usize,
}

/// Composite key `(file, function)` for tail-call failure memoization.
pub struct FileFnKey {
    file: FileId,
    function: FnId,
}

/// Cross-file symbol reference.
pub struct SymRef {
    file: FileId,
    id: SymbolId,
}

/// Pair `(start, wraps)` returned by expression printing helpers.
pub struct PrintedBounds {
    start: usize,
    wraps: bool,
}

/// Combined result of `take_quoted_sources`.
pub struct TakenQuotedSources {
    quoted: std.array_list.Managed(QuotedSource),
    text: std.array_list.Managed(u8),

    ~init() {
        _.quoted.deinit();
        _.text.deinit();
    }
}

/// Tracks byte spans of printed binding and assignment patterns.
pub struct PlacesOfPatterns {
    bound: std.AutoHashMap(PatId, TextSpan),
    assigned: std.AutoHashMap(ExprId, TextSpan),

    static fn init(allocator: std.mem.Allocator): PlacesOfPatterns {
        return PlacesOfPatterns{
            bound: std.AutoHashMap(PatId, TextSpan).init(allocator),
            assigned: std.AutoHashMap(ExprId, TextSpan).init(allocator),
        };
    }

    ~init() {
        _.bound.deinit();
        _.assigned.deinit();
    }
}

/// Per-file accumulator for quoted source snippets used in runtime error messages.
pub struct QuotedSources {
    allocator: std.mem.Allocator,
    text: std.array_list.Managed(u8),
    places: std.AutoHashMap(ExprId, TextSpan),
    places_of_patterns: PlacesOfPatterns,
    is_printed: std.array_list.Managed(u64),
    quoted: std.array_list.Managed(QuotedSource),
    quoted_in_parts: std.array_list.Managed(QuotedSource),
    line: LineCache?,
    fails_after_tail_call: std.AutoHashMap(FileFnKey, bool),

    static fn init(allocator: std.mem.Allocator): QuotedSources {
        return QuotedSources{
            allocator: allocator,
            text: std.array_list.Managed(u8).init(allocator),
            places: std.AutoHashMap(ExprId, TextSpan).init(allocator),
            places_of_patterns: PlacesOfPatterns.init(allocator),
            is_printed: std.array_list.Managed(u64).init(allocator),
            quoted: std.array_list.Managed(QuotedSource).init(allocator),
            quoted_in_parts: std.array_list.Managed(QuotedSource).init(allocator),
            line: null,
            fails_after_tail_call: std.AutoHashMap(FileFnKey, bool).init(allocator),
        };
    }

    fn keep(*_, move printed: PrintedSource): TextSpan? {
        const end = printed.text.items.len;
        const start = printed.start;
        const gaps = printed.gaps;
        _.text.deinit();
        _.places.deinit();
        _.places_of_patterns.~init();
        _.text = move printed.text;
        _.places = move printed.places;
        _.places_of_patterns = move printed.places_of_patterns;
        if (gaps == 0) {
            return TextSpan{ start: @as(u32, @intCast(start)), end: @as(u32, @intCast(end)) };
        }
        return null;
    }

    ~init() {
        _.text.deinit();
        _.places.deinit();
        _.places_of_patterns.~init();
        _.is_printed.deinit();
        _.quoted.deinit();
        _.quoted_in_parts.deinit();
        _.fails_after_tail_call.deinit();
    }
}

/// Quoted source slice captured from an independently lowered file part.
pub struct QuotedInPart {
    text: std.array_list.Managed(u8),
    quoted: std.array_list.Managed(QuotedSource),

    static fn init(allocator: std.mem.Allocator): QuotedInPart {
        return QuotedInPart{
            text: std.array_list.Managed(u8).init(allocator),
            quoted: std.array_list.Managed(QuotedSource).init(allocator),
        };
    }

    ~init() {
        _.text.deinit();
        _.quoted.deinit();
    }
}

/// Result returned when a `Printer` completes a formatting pass.
struct PrintedSource {
    text: std.array_list.Managed(u8),
    places: std.AutoHashMap(ExprId, TextSpan),
    places_of_patterns: PlacesOfPatterns,
    start: usize,
    gaps: u32,

    ~init() {
        _.text.deinit();
        _.places.deinit();
        _.places_of_patterns.~init();
    }
}

/// Comparator for sorting `QuotedSource` slices by source position.
fn quoted_source_less_than(ctx: void, lhs: QuotedSource, rhs: QuotedSource): bool {
    * = ctx;
    return lhs.position < rhs.position;
}

/// Checks whether a `QuotedSource` slice is already sorted by `.position`.
fn is_sorted_by_position(items: []const QuotedSource): bool {
    if (items.len <= 1) return true;
    let idx: usize = 1;
    while (idx < items.len) : (idx += 1) {
        if (items[idx].position < items[idx - 1].position) return false;
    }
    return true;
}

/// Merges two position-ordered `QuotedSource` lists into one sorted list.
pub fn merge_by_position(
    allocator: std.mem.Allocator,
    own_items: []const QuotedSource,
    of_parts: *std.array_list.Managed(QuotedSource),
): std.array_list.Managed(QuotedSource) {
    if (!is_sorted_by_position(of_parts.items)) {
        const empty_ctx: void = undefined;
        std.mem.sort(QuotedSource, of_parts.items, empty_ctx, quoted_source_less_than);
    }
    let merged = std.array_list.Managed(QuotedSource).initCapacity(
        allocator,
        own_items.len + of_parts.items.len,
    ) catch unreachable;
    let own_idx: usize = 0;
    for (quoted of of_parts.items) {
        while (own_idx < own_items.len && own_items[own_idx].position <= quoted.position) {
            merged.append(own_items[own_idx]) catch unreachable;
            own_idx += 1;
        }
        merged.append(quoted) catch unreachable;
    }
    while (own_idx < own_items.len) : (own_idx += 1) {
        merged.append(own_items[own_idx]) catch unreachable;
    }
    return merged;
}

/// JavaScript expression operator precedence levels.
pub enum Level: u8 {
    Lowest = 0, Comma = 1, Spread = 2, Yield = 3, Assign = 4, Conditional = 5,
    NullishCoalescing = 6, LogicalOr = 7, LogicalAnd = 8, BitwiseOr = 9,
    BitwiseXor = 10, BitwiseAnd = 11, Equals = 12, Compare = 13, Shift = 14,
    Add = 15, Multiply = 16, Exponentiation = 17, Prefix = 18, Postfix = 19,
    New = 20, Call = 21,

    fn rank(): u8 { return @intFromEnum(_); }
    fn below(): Level {
        const raw = @intFromEnum(_);
        if (raw == 0) return .Lowest;
        return @enumFromInt(raw - 1);
    }
}

/// Surrounding syntactic constraint when printing sub-expressions.
pub union(enum) Within {
    Other,
    ExpressionWithoutIn,
    /// With byte offset where the `new` starts.
    CalleeOfNew: usize,
    /// The tag of a template inside a `new` callee.
    TagInNew: usize,
}

/// Precedence and chain-parenthesization context passed down the printer.
pub struct Around {
    within: Within,
    has_parent_outside_chain: bool,

    static fn plain(): Around {
        return Around{
            within: Within{ Other: {} },
            has_parent_outside_chain: false,
        };
    }

    static fn forbidding_in(forbids_in_flag: bool): Around {
        return Around{
            within: if (forbids_in_flag)
                Within{ ExpressionWithoutIn: {} }
            else
                Within{ Other: {} },
            has_parent_outside_chain: false,
        };
    }

    fn forbids_in(): bool {
        return switch (_.within) {
            .ExpressionWithoutIn => true,
            else => false,
        };
    }

    fn forbids_call(): bool {
        return switch (_.within) {
            .CalleeOfNew => true,
            else => false,
        };
    }

    fn start_of_new(): usize? {
        return switch (_.within) {
            .CalleeOfNew start => start,
            .TagInNew start => start,
            .Other => null,
            .ExpressionWithoutIn => null,
        };
    }
}

/// Precedence and operator spelling for a binary operator.
struct OperatorInfo {
    level: Level,
    text: []const u8,
}

fn level_and_text_of(op: auto): OperatorInfo {
    return switch (op) {
        .Add => OperatorInfo{ level: .Add, text: "+" },
        .Sub => OperatorInfo{ level: .Add, text: "-" },
        .Mul => OperatorInfo{ level: .Multiply, text: "*" },
        .Div => OperatorInfo{ level: .Multiply, text: "/" },
        .Rem => OperatorInfo{ level: .Multiply, text: "%" },
        .Pow => OperatorInfo{ level: .Exponentiation, text: "**" },
        .Shl => OperatorInfo{ level: .Shift, text: "<<" },
        .Shr => OperatorInfo{ level: .Shift, text: ">>" },
        .UShr => OperatorInfo{ level: .Shift, text: ">>>" },
        .BitAnd => OperatorInfo{ level: .BitwiseAnd, text: "&" },
        .BitOr => OperatorInfo{ level: .BitwiseOr, text: "|" },
        .BitXor => OperatorInfo{ level: .BitwiseXor, text: "^" },
        .Lt => OperatorInfo{ level: .Compare, text: "<" },
        .Le => OperatorInfo{ level: .Compare, text: "<=" },
        .Gt => OperatorInfo{ level: .Compare, text: ">" },
        .Ge => OperatorInfo{ level: .Compare, text: ">=" },
        .EqEq => OperatorInfo{ level: .Equals, text: "==" },
        .NotEq => OperatorInfo{ level: .Equals, text: "!=" },
        .EqEqEq => OperatorInfo{ level: .Equals, text: "===" },
        .NotEqEq => OperatorInfo{ level: .Equals, text: "!==" },
        .In => OperatorInfo{ level: .Compare, text: "in" },
        .Instanceof => OperatorInfo{ level: .Compare, text: "instanceof" },
        .And => OperatorInfo{ level: .LogicalAnd, text: "&&" },
        .Or => OperatorInfo{ level: .LogicalOr, text: "||" },
        .Nullish => OperatorInfo{ level: .NullishCoalescing, text: "??" },
        .Comma => OperatorInfo{ level: .Comma, text: "," },
    };
}

/// Controls whether the printer emits error-message quotes or minified function source.
pub enum Purpose: u8 {
    Quote,
    QuoteOfAssignedPattern,
    Functions,
}

/// Which operand of a short-circuiting logical operator is printed when the left is constant.
union(enum) PrintedOperand {
    Left: u8,
    Right,
}

/// Deferred right-hand operand frame for iterative binary-operator printing (avoids stack overflow on 400k-term sums).
struct OpenOperator {
    expression: ExprId,
    op_tag: u8,
    op_text: []const u8,
    right: ExprId,
    right_level: Level,
    beside: Around,
    start: usize,
    wraps: bool,
    gaps: u32,
    is_comma: bool,
    is_not_eq: bool,
    is_in_or_instanceof: bool,
    is_gt: bool,
}

/// Owned stack for iterative binary operator printing.
struct OpenOperatorStack {
    items: std.array_list.Managed(OpenOperator),

    static fn init(allocator: std.mem.Allocator): OpenOperatorStack {
        return OpenOperatorStack{
            items: std.array_list.Managed(OpenOperator).init(allocator),
        };
    }

    fn push(*_, item: OpenOperator) {
        _.items.append(item) catch unreachable;
    }

    fn pop(*_): OpenOperator? {
        return _.items.pop();
    }

    ~init() {
        _.items.deinit();
    }
}

/// Owned stack of expressions for tail-call failure BFS/DFS traversal.
struct ExprWorkStack {
    items: std.array_list.Managed(ExprId),

    static fn init(allocator: std.mem.Allocator): ExprWorkStack {
        return ExprWorkStack{
            items: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    fn push(*_, expr: ExprId) {
        _.items.append(expr) catch unreachable;
    }

    fn pop(*_): ExprId? {
        return _.items.pop();
    }

    ~init() {
        _.items.deinit();
    }
}

/// Owned queue of `(FileId, FnId)` pairs for tail-call failure analysis.
struct FunctionWorkQueue {
    items: std.array_list.Managed(FileFnKey),

    static fn init(allocator: std.mem.Allocator): FunctionWorkQueue {
        return FunctionWorkQueue{
            items: std.array_list.Managed(FileFnKey).init(allocator),
        };
    }

    fn push(*_, key: FileFnKey) {
        _.items.append(key) catch unreachable;
    }

    fn contains(key: FileFnKey): bool {
        for (existing of _.items.items) {
            if (existing.file == key.file && existing.function == key.function) return true;
        }
        return false;
    }

    fn len(): usize {
        return _.items.items.len;
    }

    ~init() {
        _.items.deinit();
    }
}

/// Returns true if `byte` can appear inside a JS identifier or numeric literal token.
fn is_part_of_name(byte: u8): bool {
    return byte == '_' || byte == '$' || byte >= 0x80 || std.ascii.isAlphanumeric(byte);
}

/// The name `café` is printed as `caf\u{e9}`.
fn ends_in_name(text: []const u8): bool {
    if (text.len == 0) return false;
    const last = text[text.len - 1];
    if (last == '}') {
        let pos: usize = text.len - 1;
        while (pos > 0 && std.ascii.isHex(text[pos - 1])) {
            pos -= 1;
        }
        return std.mem.endsWith(u8, text[0..pos], "\\u{");
    }
    return is_part_of_name(last);
}

/// Checks whether a byte slice is a valid ASCII JS identifier name.
pub fn is_ascii_identifier(name: []const u8): bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (!(first == '_' || first == '$' || std.ascii.isAlphabetic(first))) return false;
    let idx: usize = 1;
    while (idx < name.len) : (idx += 1) {
        const b = name[idx];
        if (!(b == '_' || b == '$' || std.ascii.isAlphanumeric(b))) return false;
    }
    return true;
}

/// Checks whether `name` is a valid JS identifier (ASCII fast path + non-ASCII fallback).
pub fn is_js_identifier(name: []const u8): bool {
    if (name.len == 0) return false;
    if (is_all_ascii(name)) return is_ascii_identifier(name);
    const first = name[0];
    if (first < 0x80 && !(first == '_' || first == '$' || std.ascii.isAlphabetic(first))) return false;
    for (b of name) {
        if (b < 0x80 && !(b == '_' || b == '$' || std.ascii.isAlphanumeric(b))) return false;
    }
    return true;
}

fn is_all_ascii(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 0x80) return false;
    }
    return true;
}

/// Evaluates truthiness of a folded constant if statically decidable (returns null for BigInt).
fn constant_truthiness(constant: auto, queries: auto): bool? {
    return switch (constant) {
        .Undefined => false,
        .Null => false,
        .Boolean value => value,
        .Number number => number != 0.0 && !std.math.isNan(number),
        .String text => queries.atom_bytes(text).len != 0,
        .BigInt => null,
    };
}

/// Stateful source printer used for both error-message quoting and function-source minification.
pub struct PrinterState {
    allocator: std.mem.Allocator,
    text: std.array_list.Managed(u8),
    places: std.AutoHashMap(ExprId, TextSpan),
    places_of_patterns: PlacesOfPatterns,
    purpose: Purpose,
    minifies_syntax: bool,
    gaps: u32,
    end_of_number: usize,
    start: usize,
    start_of_statement: usize,
    start_of_arrow_body: usize,
    whole: WholeFunctions,

    static fn from_quoted_sources(
        allocator: std.mem.Allocator,
        sources: *QuotedSources,
        minifies_syntax_flag: bool,
    ): PrinterState {
        let taken_text = std.array_list.Managed(u8).init(allocator);
        std.mem.swap(std.array_list.Managed(u8), &taken_text, &sources.text);
        let taken_places = std.AutoHashMap(ExprId, TextSpan).init(allocator);
        std.mem.swap(std.AutoHashMap(ExprId, TextSpan), &taken_places, &sources.places);
        let taken_patterns = PlacesOfPatterns.init(allocator);
        std.mem.swap(PlacesOfPatterns, &taken_patterns, &sources.places_of_patterns);
        const start = taken_text.items.len;
        return PrinterState{
            allocator: allocator,
            text: move taken_text,
            places: move taken_places,
            places_of_patterns: move taken_patterns,
            purpose: .Quote,
            minifies_syntax: minifies_syntax_flag,
            gaps: 0,
            end_of_number: USIZE_MAX,
            start: start,
            start_of_statement: USIZE_MAX,
            start_of_arrow_body: USIZE_MAX,
            whole: WholeFunctions.init(allocator),
        };
    }

    static fn of_functions(allocator: std.mem.Allocator): PrinterState {
        return PrinterState{
            allocator: allocator,
            text: std.array_list.Managed(u8).init(allocator),
            places: std.AutoHashMap(ExprId, TextSpan).init(allocator),
            places_of_patterns: PlacesOfPatterns.init(allocator),
            purpose: .Functions,
            minifies_syntax: false,
            gaps: 0,
            end_of_number: USIZE_MAX,
            start: 0,
            start_of_statement: USIZE_MAX,
            start_of_arrow_body: USIZE_MAX,
            whole: WholeFunctions.init(allocator),
        };
    }

    fn prints_functions(): bool {
        return _.purpose == .Functions;
    }

    fn minifies(): bool {
        return _.minifies_syntax;
    }

    fn brace_would_open_block(): bool {
        return _.text.items.len == _.start_of_statement
            || _.text.items.len == _.start_of_arrow_body;
    }

    fn space_before_name(*_) {
        if (ends_in_name(_.text.items[_.start..])) _.text.append(' ') catch unreachable;
    }

    fn word(*_, w: []const u8) {
        _.space_before_name();
        _.text.appendSlice(w) catch unreachable;
    }

    fn few_characters(*_, chars: []const u8) {
        for (ch of chars) {
            _.text.append(ch) catch unreachable;
        }
    }

    /// The text of a function is minified: a space stands only between two names.
    fn print(*_, text_bytes: []const u8) {
        if (!_.prints_functions()) {
            _.text.appendSlice(text_bytes) catch unreachable;
            return;
        }
        let idx: usize = 0;
        while (idx <= text_bytes.len) {
            let word_start = idx;
            while (idx < text_bytes.len && !std.ascii.isWhitespace(text_bytes[idx])) {
                idx += 1;
            }
            const seg = text_bytes[word_start..idx];
            if (seg.len > 0 && is_part_of_name(seg[0])) _.space_before_name();
            _.text.appendSlice(seg) catch unreachable;
            if (idx >= text_bytes.len) break;
            idx += 1;
        }
    }

    fn space_before_operator_flags(*_, is_in_or_instanceof: bool, is_gt: bool) {
        if (is_in_or_instanceof) {
            if (_.text.items.len > 0 && _.text.items[_.text.items.len - 1] == '/') {
                _.text.append(' ') catch unreachable;
            } else { _.space_before_name(); }
        } else if (is_gt && std.mem.endsWith(u8, _.text.items, "--")) {
            // `-->` can end a comment.
            _.text.append(' ') catch unreachable;
        }
    }

    fn word_before_operand(*_, w: []const u8) {
        _.word(w);
        _.print(" ");
    }

    fn operator(*_, op_bytes: []const u8) {
        const tail = _.text.items[_.start..];
        const is_joined = (op_bytes[0] == '+' || op_bytes[0] == '-')
            && tail.len > 0
            && tail[tail.len - 1] == op_bytes[0];
        // `<!--` starts a comment.
        const starts_comment = std.mem.eql(u8, op_bytes, "--")
            && std.mem.endsWith(u8, _.text.items, "<!");
        if (is_joined || starts_comment) _.text.append(' ') catch unreachable;
        _.few_characters(op_bytes);
    }

    fn operation_of_constant(*_, operation: []const u8, own_level: Level, level: Level) {
        const wraps = level.rank() >= own_level.rank();
        if (wraps) _.text.append('(') catch unreachable;
        if (operation.len > 0 && operation[0] == '-') {
            _.operator("-");
            _.text.appendSlice(operation[1..]) catch unreachable;
        } else { _.word(operation); }
        if (wraps) _.text.append(')') catch unreachable;
    }

    fn non_negative_number(*_, number: f64) {
        if (_.prints_functions()) {
            let buf: [64]u8 = undefined;
            if (short_text := shortest_number_literal(&buf, number)) {
                _.text.appendSlice(short_text) catch unreachable;
                let all_digits = true;
                for (ch of short_text) {
                    if (!std.ascii.isDigit(ch)) {
                        all_digits = false;
                        break;
                    }
                }
                if (!all_digits) return;
                _.end_of_number = _.text.items.len;
                return;
            }
        }
        append_printed_number(number, &_.text);
        _.end_of_number = _.text.items.len;
    }

    fn member_name(*_, name: []const u8, starts_chain: bool, brackets: u8?) {
        if (brackets == null) {
            if (starts_chain) {
                _.text.appendSlice("?.") catch unreachable;
            } else {
                if (_.end_of_number == _.text.items.len) _.text.append(' ') catch unreachable;
                _.text.append('.') catch unreachable;
            }
            append_printed_name(name, &_.text);
            return;
        }
        const quote = brackets.?;
        if (starts_chain) {
            _.text.appendSlice("?.[") catch unreachable;
        } else { _.text.append('[') catch unreachable; }
        if (quote == '`') {
            _.text.append('`') catch unreachable;
            write_pre_quoted_string(name, &_.text, '`');
            _.text.append('`') catch unreachable;
        } else { append_printed_string(name, &_.text); }
        _.text.append(']') catch unreachable;
    }

    fn has_dot_where_syntax_is_minified(name: []const u8): bool {
        return _.minifies_syntax && is_all_ascii(name) && is_ascii_identifier(name);
    }

    fn begin_link(*_, chain_kind: auto, around: *Around): bool {
        const wraps = expression_mod.is_link_in_brackets(
            chain_kind,
            around.has_parent_outside_chain || around.forbids_call(),
        );
        if (wraps) _.text.append('(') catch unreachable;
        if (wraps || around.forbids_in()) {
            around.within = Within{ Other: {} };
        }
        around.has_parent_outside_chain = chain_kind == .No;
        return wraps;
    }

    fn finish(move _): PrintedSource {
        _.whole.~init();
        return PrintedSource{
            text: move _.text,
            places: move _.places,
            places_of_patterns: move _.places_of_patterns,
            start: _.start,
            gaps: _.gaps,
        };
    }

    ~init() {
        _.text.deinit();
        _.places.deinit();
        _.places_of_patterns.~init();
        _.whole.~init();
    }
}

/// Returns the folded constant for `expression` when valid under `bun run` quoting rules.
fn printer_constant_of(file: auto, printer: *const PrinterState, expression: ExprId): (@TypeOf(file.decisions().constant_payload_type()))? {
    const hir = file.hir;
    const decisions = file.decisions();
    if (!decisions.is_constant_in_bun_run(hir, expression)) return null;
    return printer_constant_unless_template(file, printer, expression);
}

fn printer_constant_unless_template(file: auto, printer: *const PrinterState, expression: ExprId): (@TypeOf(file.decisions().constant_payload_type()))? {
    const hir = file.hir;
    const decisions = file.decisions();
    const is_template = hir.exprAt(expression).kind == .Template
        || (!printer.minifies() && hir.expr_flags(expression).contains_template_literal());
    if (is_template) return null;
    return switch (decisions.constant(hir, expression)) {
        .Constant c => c,
        .ConstantOutsideDeadZone c => c,
        .Unknown => null,
    };
}

fn printer_is_hidden(file: auto, printer: *const PrinterState, constant_atom: Atom): bool {
    return printer.prints_functions() && file.may_hide_constant(constant_atom);
}

fn printer_number(file: auto, printer: *PrinterState, number: f64, level: Level) {
    if (std.math.isNan(number) && printer_is_hidden(file, printer, file.known_atoms().NaN)) {
        printer.operation_of_constant("0/0", .Multiply, level);
        return;
    }
    if (std.math.isInf(number) && printer_is_hidden(file, printer, file.known_atoms().Infinity)) {
        const operation = if (std.math.signbit(number)) "-1/0" else "1/0";
        printer.operation_of_constant(operation, .Multiply, level);
        return;
    }
    if (std.math.isNan(number)) {
        printer.word("NaN");
        return;
    }
    if (std.math.isInf(number)) {
        const is_neg = std.math.signbit(number);
        const wraps = is_neg && level.rank() >= Level.Prefix.rank();
        if (wraps) printer.text.append('(') catch unreachable;
        if (is_neg) printer.operator("-");
        printer.word("Infinity");
        if (wraps) printer.text.append(')') catch unreachable;
        return;
    }
    if (!std.math.signbit(number)) {
        printer.space_before_name();
        printer.non_negative_number(number);
    } else if (level.rank() >= Level.Prefix.rank()) {
        printer.text.appendSlice("(-") catch unreachable;
        printer.non_negative_number(@abs(number));
        printer.text.append(')') catch unreachable;
    } else {
        printer.operator("-");
        printer.non_negative_number(@abs(number));
    }
}

fn printer_constant(file: auto, printer: *PrinterState, constant: auto, level: Level) {
    switch (constant) {
        .Undefined => {
            if (printer_is_hidden(file, printer, file.known_atoms().@"undefined")) {
                printer.operation_of_constant("void 0", .Prefix, level);
            } else { printer.word("undefined"); }
        },
        .Null => printer.word("null"),
        .Boolean value => printer.word(if (value) "true" else "false"),
        .Number number => printer_number(file, printer, number, level),
        .String text => { append_printed_string(file.queries.atom_bytes(text), &printer.text); },
        .BigInt digits => {
            printer.word(file.queries.atom_bytes(digits));
            if (printer.text.items.len == 0 || printer.text.items[printer.text.items.len - 1] != 'n') {
                printer.text.append('n') catch unreachable;
            }
        },
    }
}

fn printer_list(file: auto, printer: *PrinterState, list_span: auto) {
    const hir = file.hir;
    let idx: u32 = 0;
    while (idx < list_span.len) : (idx += 1) {
        if (idx > 0) printer.print(", ");
        const item = hir.id_at(list_span, @as(usize, idx));
        printer_expression(file, printer, item, .Comma, Around.plain());
    }
}

fn printer_characters(file: auto, printer: *PrinterState, text_atom: Atom, quote: u8) {
    write_pre_quoted_string(file.queries.atom_bytes(text_atom), &printer.text, quote);
}

fn printer_name_kind_in_pattern(file: auto, key: auto, written_as: auto): @TypeOf(written_as) {
    switch (key) {
        .Name key_atom => {
            if (written_as == .StringLiteral && is_all_ascii(file.queries.atom_bytes(key_atom))) return .Identifier;
        },
        else => {},
    }
    return written_as;
}

fn printer_prints_key_as_name(file: auto, key_bytes: []const u8, written_as: auto): bool {
    const minifies = file.inputs.options.removable.minifies_syntax();
    return switch (written_as) {
        .Identifier => is_js_identifier(key_bytes),
        .Jsx => is_js_identifier(key_bytes),
        .StringLiteral => minifies && is_all_ascii(key_bytes) && is_ascii_identifier(key_bytes),
        else => false,
    };
}

fn printer_numeric_key(file: auto, printer: *PrinterState, key_bytes: []const u8) {
    const parsed = std.fmt.parseFloat(f64, key_bytes) catch null;
    if (num := parsed) {
        printer_number(file, printer, num, .Lowest);
    } else { printer.word(key_bytes); }
}

fn printer_key(file: auto, printer: *PrinterState, key_bytes: []const u8, written_as: auto): bool {
    if (printer_prints_key_as_name(file, key_bytes, written_as)) {
        printer.space_before_name();
        append_printed_name(key_bytes, &printer.text);
        return true;
    }
    switch (written_as) {
        .Identifier => append_string_literal(key_bytes, false, &printer.text),
        .StringLiteral => append_string_literal(key_bytes, false, &printer.text),
        .Jsx => append_string_literal(key_bytes, false, &printer.text),
        .NumericLiteral => printer_numeric_key(file, printer, key_bytes),
        .ComputedString => {
            printer.text.append('[') catch unreachable;
            append_printed_string(key_bytes, &printer.text);
            printer.text.append(']') catch unreachable;
        },
        .ComputedNumber => {
            printer.text.append('[') catch unreachable;
            printer_numeric_key(file, printer, key_bytes);
            printer.text.append(']') catch unreachable;
        },
    }
    return false;
}

/// Prints a binding pattern for error quoting or delegates to function-source printing.
pub fn printer_pattern(file: auto, printer: *PrinterState, pat_id: PatId) {
    if (printer.prints_functions()) {
        file.print_pattern_of_function(printer, pat_id);
        return;
    }
    const hir = file.hir;
    const written = hir.patAt(pat_id);
    const start = printer.text.items.len;
    const gaps_before = printer.gaps;
    let is_nested = false;
    switch (written.kind) {
        .Missing => {},
        .Ident name => {
            printer.space_before_name();
            append_printed_name(
                load_test_names.written_name_of_local(file.queries.atom_bytes(name)),
                &printer.text,
            );
        },
        .Array elements => {
            is_nested = true;
            if (!is_on_one_line(file, written.pos, written.end)) {
                printer.gaps += 1;
            } else {
                printer.text.append('[') catch unreachable;
                const count = elements.len;
                let idx: u32 = 0;
                while (idx < count) : (idx += 1) {
                    const elem_id = hir.id_at(elements, @as(usize, idx));
                    const element = hir.patElemAt(elem_id);
                    if (idx > 0) printer.text.appendSlice(", ") catch unreachable;
                    if (element.is_rest) printer.text.appendSlice("...") catch unreachable;
                    printer_pattern(file, printer, element.pat);
                    printer_default_of_pattern(file, printer, element.default);
                    if (idx + 1 == count && hir.patAt(element.pat).kind == .Missing) {
                        printer.text.append(',') catch unreachable;
                    }
                }
                printer.text.append(']') catch unreachable;
            }
        },
        .Object properties => {
            is_nested = true;
            if (!is_on_one_line(file, written.pos, written.end)) {
                printer.gaps += 1;
            } else {
                printer.text.append('{') catch unreachable;
                let idx: u32 = 0;
                while (idx < properties.len) : (idx += 1) {
                    const prop_id = hir.id_at(properties, @as(usize, idx));
                    const property = hir.patPropAt(prop_id);
                    printer.text.appendSlice(if (idx > 0) ", " else " ") catch unreachable;
                    if (property.is_rest) {
                        printer.text.appendSlice("...") catch unreachable;
                    } else {
                        switch (property.key) {
                            .Computed key_expr => {
                                printer.text.append('[') catch unreachable;
                                printer_expression(file, printer, key_expr, .Comma, Around.plain());
                                printer.text.appendSlice("]: ") catch unreachable;
                            },
                            .Name key_atom => {
                                const key_bytes = file.queries.atom_bytes(key_atom);
                                let is_named_like_key = false;
                                switch (hir.patAt(property.value).kind) {
                                    .Ident val_name => {
                                        is_named_like_key = std.mem.eql(
                                            u8,
                                            file.queries.atom_bytes(val_name),
                                            key_bytes,
                                        );
                                    },
                                    else => {},
                                }
                                const kind = printer_name_kind_in_pattern(
                                    file,
                                    property.key,
                                    property.name_kind,
                                );
                                if (!(is_named_like_key && printer_prints_key_as_name(file, key_bytes, kind))) {
                                    * = printer_key(file, printer, key_bytes, kind);
                                    printer.text.appendSlice(": ") catch unreachable;
                                }
                            },
                            .None => printer.gaps += 1,
                            .Private => printer.gaps += 1,
                        }
                    }
                    printer_pattern(file, printer, property.value);
                    printer_default_of_pattern(file, printer, property.default);
                }
                printer.text.appendSlice(if (properties.len == 0) "}" else " }") catch unreachable;
            }
        },
    }
    if (is_nested && printer.gaps == gaps_before) {
        const place = TextSpan{
            start: @as(u32, @intCast(start)),
            end: @as(u32, @intCast(printer.text.items.len)),
        };
        printer.places_of_patterns.bound.put(pat_id, place) catch unreachable;
    }
}

fn printer_default_of_pattern(file: auto, printer: *PrinterState, default_expr: ExprId) {
    if (!file.hir.is_expr_none(default_expr)) {
        printer.print(" = ");
        printer_expression(file, printer, default_expr, .Comma, Around.plain());
    }
}

fn printer_parameters(file: auto, printer: *PrinterState, fn_id: FnId) {
    const hir = file.hir;
    const written = hir.fnAt(fn_id);
    printer.text.append('(') catch unreachable;
    let idx: u32 = 0;
    while (idx < written.params.len) : (idx += 1) {
        const param_id = hir.id_at(written.params, @as(usize, idx));
        const parameter = hir.paramAt(param_id);
        if (idx > 0) printer.print(", ");
        if (parameter.flags.contains_rest()) printer.text.appendSlice("...") catch unreachable;
        printer_pattern(file, printer, parameter.pat);
        printer_default_of_pattern(file, printer, parameter.default);
    }
    printer.text.append(')') catch unreachable;
}

fn printer_function_without_statements(file: auto, printer: *PrinterState, fn_id: FnId) {
    const written = file.hir.fnAt(fn_id);
    if (written.flags.contains_async()) printer.word("async ");
    if (written.kind != .Arrow) {
        printer.word("function");
        if (written.flags.contains_generator()) printer.text.appendSlice("* ") catch unreachable;
        if (written.name != ATOM_NONE) {
            printer.space_before_name();
            append_printed_name(
                load_test_names.written_name_of_local(file.queries.atom_bytes(written.name)),
                &printer.text,
            );
        }
    }
    printer_parameters(file, printer, fn_id);
    printer.text.appendSlice(if (written.kind == .Arrow) " => {}" else " {}") catch unreachable;
}

fn printer_arrow(file: auto, printer: *PrinterState, fn_id: FnId, body: ExprId, forbids_in_flag: bool) {
    if (file.hir.fnAt(fn_id).flags.contains_async()) printer.word("async ");
    printer_parameters(file, printer, fn_id);
    printer.text.appendSlice(" => ") catch unreachable;
    printer.start_of_arrow_body = printer.text.items.len;
    const around = Around.forbidding_in(forbids_in_flag);
    printer_expression(file, printer, body, .Comma, around);
}

fn printer_property(file: auto, printer: *PrinterState, prop_id: PropId) {
    const hir = file.hir;
    const property = hir.propAt(prop_id);
    if (property.kind == .Spread) {
        printer.text.appendSlice("...") catch unreachable;
        printer_expression(file, printer, property.value, .Comma, Around.plain());
        return;
    }
    if (property.kind == .Init || property.kind == .Shorthand) {
        switch (property.key) {
            .Name key_atom => {
                const value = skip_to_written_expression(file, property.value);
                const text = file.queries.atom_bytes(key_atom);
                let is_named_like_key = false;
                if (written_imp := written_name_of_hoisted_import(file, value)) {
                    is_named_like_key = std.mem.eql(u8, written_imp, text);
                } else {
                    switch (hir.exprAt(value).kind) {
                        .Ident name => {
                            const local_written = load_test_names.written_name_of_local(
                                file.queries.atom_bytes(name),
                            );
                            is_named_like_key = std.mem.eql(u8, local_written, text)
                                && printer_constant_of(file, printer, value) == null;
                        },
                        else => {},
                    }
                }
                if (printer.prints_functions()
                    && property.kind == .Shorthand
                    && hir.exprAt(value).kind == .Assign)
                {
                    printer_expression(file, printer, value, .Comma, Around.plain());
                    return;
                }
                const is_name = printer_key(file, printer, text, property.name_kind);
                const sets_prototype = key_atom == file.known_atoms().__proto__
                    && property.kind == .Init;
                if (is_name && is_named_like_key && !sets_prototype) return;
                printer.print(": ");
                printer_expression(file, printer, property.value, .Comma, Around.plain());
                return;
            },
            .Computed key_expr => {
                if (property.kind == .Init) {
                    printer.text.append('[') catch unreachable;
                    printer_expression(file, printer, key_expr, .Comma, Around.plain());
                    printer.print("]: ");
                    printer_expression(file, printer, property.value, .Comma, Around.plain());
                    return;
                }
            },
            else => {},
        }
    }
    printer.gaps += 1;
}

fn printer_call(
    file: auto,
    printer: *PrinterState,
    site: auto,
    around_in: Around,
    level: Level,
): PrintedBounds {
    let wraps = level.rank() >= Level.New.rank() || around_in.forbids_call();
    if (expression_mod.is_link_in_brackets(site.chain, around_in.has_parent_outside_chain)) wraps = true;
    if (wraps) printer.text.append('(') catch unreachable;
    const start = printer.text.items.len;
    const around = Around{
        within: Within{ Other: {} },
        has_parent_outside_chain: site.chain == .No,
    };
    printer_expression(file, printer, site.callee, .Postfix, around);
    if (site.chain == .Start) printer.text.appendSlice("?.") catch unreachable;
    printer.text.append('(') catch unreachable;
    printer_list(file, printer, site.args);
    printer.text.append(')') catch unreachable;
    return PrintedBounds{ start: start, wraps: wraps };
}

/// Finds the one operand that is printed where a constant stands on the left of `&&`, `||`, or `??`.
fn find_printed_operand_is_right(file: auto, printer: *const PrinterState, op: auto, left: ExprId): bool? {
    if (op != .And && op != .Or && op != .Nullish) return null;
    const constant_opt = printer_constant_of(file, printer, expression_mod.skip_type_syntax(file, left));
    if (constant_opt == null) return null;
    const constant = constant_opt.?;
    if (op == .And) return constant_truthiness(constant, file.queries);
    if (op == .Or) {
        if (truthy := constant_truthiness(constant, file.queries)) return !truthy;
        return null;
    }
    return switch (constant) {
        .Undefined => true,
        .Null => true,
        else => false,
    };
}

/// `true ? a : b` and `true && a` are printed as `a`.
fn skip_to_printed_operand(file: auto, printer: *const PrinterState, start_expr: ExprId): ExprId {
    const hir = file.hir;
    let expression = start_expr;
    while (true) {
        expression = expression_mod.skip_type_syntax(file, expression);
        switch (hir.exprAt(expression).kind) {
            .Cond cond => {
                const test_const = printer_constant_of(
                    file,
                    printer,
                    expression_mod.skip_type_syntax(file, cond.test_expr),
                );
                if (c := test_const) {
                    if (truthy := constant_truthiness(c, file.queries)) {
                        const branches = hir.branches(cond.branches);
                        expression = if (truthy) branches.yes else branches.no;
                        continue;
                    }
                }
                return expression;
            },
            .Binary bin => {
                if (prints_right := find_printed_operand_is_right(file, printer, bin.op, bin.left)) {
                    expression = if (prints_right) bin.right else bin.left;
                    continue;
                }
                return expression;
            },
            else => return expression,
        }
    }
}

fn is_and_or_or_operand(file: auto, printer: *const PrinterState, operand: ExprId): bool {
    const target = skip_to_printed_operand(file, printer, operand);
    return switch (file.hir.exprAt(target).kind) {
        .Binary bin => bin.op == .And || bin.op == .Or,
        else => false,
    };
}

/// Iteratively prints chains of binary operators without risking call-stack overflow.
fn printer_operators(
    file: auto,
    printer: *PrinterState,
    start_expr: ExprId,
    start_level: Level,
    start_around: Around,
) {
    const hir = file.hir;
    let open = OpenOperatorStack.init(printer.allocator);
    let expression = start_expr;
    let level = start_level;
    let around = start_around;

    while (true) {
        expression = expression_mod.skip_type_syntax(file, expression);
        const kind = hir.exprAt(expression).kind;
        let op = undefined;
        let left: ExprId = 0;
        let right: ExprId = 0;
        switch (kind) {
            .Binary bin => {
                op = bin.op;
                left = bin.left;
                right = bin.right;
            },
            else => {
                printer_expression(file, printer, expression, level, around);
                break;
            },
        }
        const left_is_const = printer_constant_of(file, printer, expression_mod.skip_type_syntax(file, left)) != null;
        const right_is_const = printer_constant_of(file, printer, expression_mod.skip_type_syntax(file, right)) != null;
        const is_equality = op == .EqEq || op == .NotEq || op == .EqEqEq || op == .NotEqEq;
        if (printer.prints_functions() && is_equality && left_is_const && !right_is_const) {
            const tmp = left;
            left = right;
            right = tmp;
        }
        if (hir.copied_factory_of(expression) != null) {
            expression = right;
            continue;
        }
        if (constant := printer_constant_of(file, printer, expression)) {
            functions.skip_replaced_texts_of(printer, expression, file);
            printer_constant(file, printer, constant, level);
            break;
        }
        if (prints_right := find_printed_operand_is_right(file, printer, op, left)) {
            if (prints_right) {
                if (functions.skip_replaced_texts_beside(printer, right, expression, file)) {
                    functions.reference_as_value(printer, right) catch unreachable;
                    break;
                }
                expression = right;
                continue;
            } else {
                const left_const = printer_constant_of(file, printer, expression_mod.skip_type_syntax(file, left)).?;
                functions.skip_replaced_texts_of(printer, expression, file);
                printer_constant(file, printer, left_const, level);
                break;
            }
        }
        if (op == .Comma && printer.minifies() && left_is_const) {
            const right_kind = hir.exprAt(expression_mod.skip_type_syntax(file, right)).kind;
            const names_callee = right_kind == .Dot || right_kind == .Index || right_kind == .Ident;
            if (!names_callee) {
                expression = right;
                continue;
            }
        }
        const info = level_and_text_of(op);
        const own_level = info.level;
        const begins_with_literal = printer.brace_would_open_block()
            && hir.exprAt(expression_mod.skip_type_syntax(file, left)).kind == .Object;
        const wraps = level.rank() >= own_level.rank()
            || (op == .In && around.forbids_in())
            || begins_with_literal;
        if (wraps) printer.text.append('(') catch unreachable;
        let left_level = own_level.below();
        let right_level = own_level.below();
        if (op == .Pow) {
            left_level = own_level;
        } else if (op != .Comma) {
            right_level = own_level;
        }
        if (op == .Nullish) {
            if (is_and_or_or_operand(file, printer, left)) left_level = .Prefix;
            if (is_and_or_or_operand(file, printer, right)) right_level = .Prefix;
        }
        if (op == .Pow) {
            const base = skip_to_printed_operand(file, printer, left);
            const is_prefixed = switch (hir.exprAt(base).kind) {
                .Await => true,
                .Unary un => un.op == .Plus
                    || un.op == .Minus
                    || un.op == .BitNot
                    || un.op == .Not
                    || un.op == .Typeof
                    || un.op == .Void
                    || un.op == .Delete,
                else => false,
            };
            if (is_prefixed
                || printer_constant_of(file, printer, base) != null
                || printer.whole.enum_member_values.contains(base))
            {
                left_level = .Call;
            }
        }
        const beside = Around.forbidding_in(around.forbids_in() || wraps);
        open.push(OpenOperator{
            expression: expression,
            op_tag: @intFromEnum(op),
            op_text: info.text,
            right: right,
            right_level: right_level,
            beside: beside,
            start: printer.text.items.len,
            wraps: wraps,
            gaps: printer.gaps,
            is_comma: op == .Comma,
            is_not_eq: op == .NotEq,
            is_in_or_instanceof: op == .In || op == .Instanceof,
            is_gt: op == .Gt,
        });
        if (op == .In) {
            switch (hir.exprAt(left).kind) {
                .PrivateIdentifier name => {
                    const shown = file.name_shown_at(left, name);
                    append_printed_name(shown, &printer.text);
                    * = functions.find_replaced_text(printer, hir.exprAt(left).pos, hir.exprAt(left).end);
                    break;
                },
                else => {},
            }
        }
        expression = left;
        level = left_level;
        around = beside;
    }

    while (op_frame := open.pop()) {
        if (!op_frame.is_comma) printer.print(" ");
        if (printer.prints_functions()) {
            printer.space_before_operator_flags(op_frame.is_in_or_instanceof, op_frame.is_gt);
        }
        printer.few_characters(op_frame.op_text);
        printer.print(" ");
        if (op_frame.is_not_eq && printer.prints_functions() && functions.is_undefined(printer, op_frame.right)) {
            printer.word("null");
        } else {
            printer_expression(file, printer, op_frame.right, op_frame.right_level, op_frame.beside);
        }
        const end = printer.text.items.len;
        if (op_frame.wraps) printer.text.append(')') catch unreachable;
        if (op_frame.is_in_or_instanceof
            && printer.gaps == op_frame.gaps
            && !printer.prints_functions())
        {
            const span = TextSpan{ start: @as(u32, @intCast(op_frame.start)), end: @as(u32, @intCast(end)) };
            printer.places.put(op_frame.expression, span) catch unreachable;
        }
    }
}

fn printer_unary(file: auto, printer: *PrinterState, op: auto, operand: ExprId, level: Level): PrintedBounds {
    const is_postfix = op == .PostInc || op == .PostDec;
    const req_level = if (is_postfix) Level.Postfix else Level.Prefix;
    const wraps = level.rank() >= req_level.rank();
    if (wraps) printer.text.append('(') catch unreachable;
    const start = printer.text.items.len;
    if (is_postfix) {
        printer_expression(file, printer, operand, Level.Postfix.below(), Around.plain());
        printer.text.appendSlice(if (op == .PostInc) "++" else "--") catch unreachable;
        return PrintedBounds{ start: start, wraps: wraps };
    }
    switch (op) {
        .Typeof => printer.word_before_operand("typeof"),
        .Void => printer.word_before_operand("void"),
        .Delete => printer.word_before_operand("delete"),
        .Plus => printer.operator("+"),
        .Minus => printer.operator("-"),
        .BitNot => printer.operator("~"),
        .Not => printer.operator("!"),
        .PreInc => printer.operator("++"),
        .PreDec => printer.operator("--"),
        else => {},
    }
    const constant_opt = printer_constant_of(file, printer, skip_to_written_expression(file, operand));
    let is_printed_as_name = false;
    if (c := constant_opt) {
        is_printed_as_name = switch (c) {
            .Undefined => true,
            .Number number => !std.math.isFinite(number),
            else => false,
        };
    }
    if (op == .Delete && is_printed_as_name) {
        // Strict code may not delete a name.
        printer.operation_of_constant("void 0", .Prefix, Level.Prefix.below());
    } else {
        printer_expression(file, printer, operand, Level.Prefix.below(), Around.plain());
    }
    return PrintedBounds{ start: start, wraps: wraps };
}

/// Core expression printer dispatching over every HIR expression kind.
pub fn printer_expression(
    file: auto,
    printer: *PrinterState,
    raw_expr: ExprId,
    level: Level,
    around_in: Around,
) {
    const hir = file.hir;
    const expression = skip_to_written_expression(file, raw_expr);
    if (printer.prints_functions() && file.print_expression_of_function(printer, expression, level, around_in)) return;
    const imported_name = written_name_of_hoisted_import(file, expression);
    if (imported_name == null) {
        if (constant := printer_constant_of(file, printer, expression)) {
            functions.skip_replaced_texts_of(printer, expression, file);
            printer_constant(file, printer, constant, level);
            return;
        }
    }
    let around = around_in;
    const gaps_before = printer.gaps;
    const kind = hir.exprAt(expression).kind;
    let bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };

    if (imported_name != null && (kind == .Ident || kind == .Dot)) {
        printer.space_before_name();
        bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
        append_printed_name(imported_name.?, &printer.text);
    } else {
        switch (kind) {
            .Missing => {
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .Ident name => {
                const written = load_test_names.written_name_of_local(file.queries.atom_bytes(name));
                if (written.len > 0 && written[0] == '%') {
                    printer.gaps += 1;
                    bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                } else {
                    printer.space_before_name();
                    bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                    if (printer.prints_functions()) {
                        append_printed_name(written, &printer.text);
                    } else { append_written_identifier(file, expression, written, &printer.text); }
                }
            },
            .This => {
                printer.word("this");
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .Super => {
                printer.word("super");
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .ImportMeta => {
                printer.word("import.meta");
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .NewTarget => {
                printer.word("new.target");
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .Regex => {
                if (!printer.prints_functions()) printer.space_before_name();
                if (printer.text.items.len > 0 && printer.text.items[printer.text.items.len - 1] == '/') {
                    printer.text.append(' ') catch unreachable;
                }
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                const node = hir.exprAt(expression);
                const slice = hir.text[@as(usize, node.pos)..@as(usize, node.end)];
                append_escaped_regex_bytes(slice, &printer.text, &printer.gaps);
            },
            .Spread operand => {
                printer.text.appendSlice("...") catch unreachable;
                printer_expression(file, printer, operand, .Comma, Around.plain());
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
            .Dot dot => {
                const wraps = printer.begin_link(dot.chain, &around);
                const start = around.start_of_new() ?? printer.text.items.len;
                printer_expression(file, printer, dot.obj, .Postfix, around);
                const shown = file.name_shown_at(expression, dot.name);
                const is_of_import_meta = dot.chain == .No
                    && hir.exprAt(dot.obj).kind == .ImportMeta
                    && is_all_ascii(shown)
                    && is_ascii_identifier(shown);
                const stays_in_brackets = hir.is_written_in_brackets(expression)
                    && !is_of_import_meta
                    && !printer.has_dot_where_syntax_is_minified(shown);
                let quote: u8? = null;
                if (stays_in_brackets) {
                    if (printer.minifies()) {
                        quote = '"';
                    } else { quote = hir.text[@as(usize, hir.name_pos(expression))]; }
                }
                printer.member_name(shown, dot.chain == .Start, quote);
                if (printer.prints_functions()) {
                    const name_pos = hir.name_pos(expression);
                    * = functions.find_replaced_text(printer, name_pos, hir.exprAt(expression).end);
                }
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Index idx => {
                const wraps = printer.begin_link(idx.chain, &around);
                const start = around.start_of_new() ?? printer.text.items.len;
                printer_expression(file, printer, idx.obj, .Postfix, around);
                let dot_name: ([]const u8)? = null;
                if (c := printer_constant_of(file, printer, expression_mod.skip_type_syntax(file, idx.index))) {
                    switch (c) {
                        .String text_atom => {
                            const bytes = file.queries.atom_bytes(text_atom);
                            if (printer.has_dot_where_syntax_is_minified(bytes)) dot_name = bytes;
                        },
                        else => {},
                    }
                }
                if (name_bytes := dot_name) {
                    printer.member_name(name_bytes, idx.chain == .Start, null);
                } else {
                    printer.text.appendSlice(if (idx.chain == .Start) "?.[" else "[") catch unreachable;
                    printer_expression(file, printer, idx.index, .Lowest, Around.plain());
                    printer.text.append(']') catch unreachable;
                }
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Call site_id => { bounds = printer_call(file, printer, hir.callAt(site_id), around, level); },
            .New site_id => {
                if (load_objects.is_created_below(hir, expression)) {
                    const wraps = level.rank() >= Level.New.rank() || around.forbids_call();
                    if (wraps) printer.text.append('(') catch unreachable;
                    const start = printer.text.items.len;
                    printer.word("Object.create(");
                    printer_expression(file, printer, hir.callAt(site_id).callee, .Comma, Around.plain());
                    printer.text.append(')') catch unreachable;
                    bounds = PrintedBounds{ start: start, wraps: wraps };
                } else {
                    const site = hir.callAt(site_id);
                    const wraps = level.rank() >= Level.Call.rank();
                    if (wraps) printer.text.append('(') catch unreachable;
                    printer.space_before_name();
                    let start = printer.text.items.len;
                    if (!wraps) {
                        if (s := around.start_of_new()) {
                            start = s;
                        }
                    }
                    printer.word_before_operand("new");
                    const callee_around = Around{
                        within: Within{ CalleeOfNew: start },
                        has_parent_outside_chain: printer.prints_functions(),
                    };
                    printer_expression(file, printer, site.callee, .New, callee_around);
                    if (site.args.len != 0 || level.rank() >= Level.Postfix.rank()) {
                        printer.text.append('(') catch unreachable;
                        printer_list(file, printer, site.args);
                        printer.text.append(')') catch unreachable;
                    }
                    bounds = PrintedBounds{ start: start, wraps: wraps };
                }
            },
            .Unary un => { bounds = printer_unary(file, printer, un.op, un.operand, level); },
            .Binary => {
                printer_operators(file, printer, expression, level, around);
                return;
            },
            .Assign asgn => {
                const target = expression_mod.skip_type_syntax(file, asgn.target);
                const begins_with_brace = printer.brace_would_open_block()
                    && hir.exprAt(target).kind == .Object;
                const wraps = level.rank() >= Level.Assign.rank() || begins_with_brace;
                if (wraps) printer.text.append('(') catch unreachable;
                const start = printer.text.items.len;
                const beside = Around.forbidding_in(around.forbids_in() || wraps);
                printer_expression(file, printer, target, .Assign, beside);
                printer.print(" ");
                if (op := asgn.op) {
                    printer.text.appendSlice(level_and_text_of(op).text) catch unreachable;
                }
                printer.print("= ");
                printer_expression(file, printer, asgn.value, Level.Assign.below(), beside);
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Cond cond => {
                const test_const = printer_constant_of(
                    file,
                    printer,
                    expression_mod.skip_type_syntax(file, cond.test_expr),
                );
                if (c := test_const) {
                    if (truthy := constant_truthiness(c, file.queries)) {
                        const branches = hir.branches(cond.branches);
                        const kept = if (truthy) branches.yes else branches.no;
                        if (functions.skip_replaced_texts_beside(printer, kept, expression, file)) {
                            functions.reference_as_value(printer, kept) catch unreachable;
                            return;
                        }
                        printer_expression(file, printer, kept, level, around);
                        return;
                    }
                }
                const branches = hir.branches(cond.branches);
                const wraps = level.rank() >= Level.Conditional.rank();
                if (wraps) printer.text.append('(') catch unreachable;
                const start = printer.text.items.len;
                const beside = Around.forbidding_in(around.forbids_in() && !wraps);
                const test_node = if (printer.prints_functions())
                    functions.simplify_test(printer, cond.test_expr, file)
                else
                    cond.test_expr;
                const around_test = Around{
                    within: beside.within,
                    has_parent_outside_chain: around.has_parent_outside_chain,
                };
                printer_expression(file, printer, test_node, .Conditional, around_test);
                printer.print(" ? ");
                printer_expression(file, printer, branches.yes, .Yield, Around.plain());
                printer.print(" : ");
                printer_expression(file, printer, branches.no, .Yield, beside);
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Await operand => {
                const wraps = level.rank() >= Level.Prefix.rank();
                if (wraps) printer.text.append('(') catch unreachable;
                printer.space_before_name();
                const start = printer.text.items.len;
                printer.word_before_operand("await");
                printer_expression(file, printer, operand, Level.Prefix.below(), Around.plain());
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .String text_atom => {
                const start = printer.text.items.len;
                printer.text.append('`') catch unreachable;
                printer_characters(file, printer, text_atom, '`');
                printer.text.append('`') catch unreachable;
                bounds = PrintedBounds{ start: start, wraps: false };
            },
            .Template tmpl => {
                const start = printer.text.items.len;
                const texts = hir.template_texts(tmpl.exprs);
                printer.text.append('`') catch unreachable;
                printer_characters(file, printer, hir.id_at(texts, 0), '`');
                let idx: u32 = 0;
                while (idx < tmpl.exprs.len) : (idx += 1) {
                    const substitution = hir.id_at(tmpl.exprs, @as(usize, idx));
                    printer.text.appendSlice("${") catch unreachable;
                    printer_expression(file, printer, substitution, .Lowest, Around.plain());
                    printer.text.append('}') catch unreachable;
                    printer_characters(file, printer, hir.id_at(texts, @as(usize, idx) + 1), '`');
                }
                printer.text.append('`') catch unreachable;
                bounds = PrintedBounds{ start: start, wraps: false };
            },
            .TaggedTemplate site_id => {
                const parts = hir.template_parts(hir.template_of(site_id));
                let all_ascii = true;
                for (part of parts) {
                    if (!is_all_ascii(file.queries.atom_bytes(part.raw))) {
                        all_ascii = false;
                        break;
                    }
                }
                if (!all_ascii) {
                    printer.gaps += 1;
                    bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                } else {
                    const start = around.start_of_new() ?? printer.text.items.len;
                    let tag_within = Within{ Other: {} };
                    if (s := around.start_of_new()) { tag_within = Within{ TagInNew: s }; }
                    const tag_around = Around{
                        within: tag_within,
                        has_parent_outside_chain: printer.prints_functions(),
                    };
                    const site = hir.callAt(site_id);
                    printer_expression(file, printer, site.callee, .Postfix, tag_around);
                    printer.text.append('`') catch unreachable;
                    let sub_idx: u32 = 0;
                    let part_idx: usize = 0;
                    while (part_idx < parts.len) : (part_idx += 1) {
                        if (part_idx > 0) {
                            printer.text.appendSlice("${") catch unreachable;
                            if (sub_idx < site.args.len) {
                                const sub = hir.id_at(site.args, @as(usize, sub_idx));
                                sub_idx += 1;
                                printer_expression(file, printer, sub, .Lowest, Around.plain());
                            } else { printer.gaps += 1; }
                            printer.text.append('}') catch unreachable;
                        }
                        printer.text.appendSlice(file.queries.atom_bytes(parts[part_idx].raw)) catch unreachable;
                    }
                    printer.text.append('`') catch unreachable;
                    bounds = PrintedBounds{ start: start, wraps: false };
                }
            },
            .Yield y => {
                const wraps = level.rank() >= Level.Assign.rank();
                if (wraps) printer.text.append('(') catch unreachable;
                printer.space_before_name();
                const start = printer.text.items.len;
                printer.text.appendSlice(if (y.star) "yield*" else "yield") catch unreachable;
                if (!hir.is_expr_none(y.value)) {
                    printer.print(" ");
                    const beside = Around.forbidding_in(around.forbids_in() && !wraps);
                    printer_expression(file, printer, y.value, .Yield, beside);
                }
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Fn fn_id => {
                const fn_node = hir.fnAt(fn_id);
                const wraps = if (fn_node.kind == .Arrow)
                    level.rank() >= Level.Assign.rank()
                else
                    printer.text.items.len == printer.start_of_statement;
                if (wraps) printer.text.append('(') catch unreachable;
                const start = printer.text.items.len;
                switch (fn_node.body) {
                    .Expr body => printer_arrow(file, printer, fn_id, body, around.forbids_in() && !wraps),
                    .Block statements => {
                        if (statements.len == 0) {
                            printer_function_without_statements(file, printer, fn_id);
                        } else { printer.gaps += 1; }
                    },
                    .None => printer.gaps += 1,
                }
                bounds = PrintedBounds{ start: start, wraps: wraps };
            },
            .Array items => {
                const node = hir.exprAt(expression);
                if (items.len == 0 || is_on_one_line(file, node.pos, node.end)) {
                    const start = printer.text.items.len;
                    printer.text.append('[') catch unreachable;
                    let ends_in_hole = false;
                    if (items.len > 0) {
                        const last = hir.id_at(items, @as(usize, items.len - 1));
                        ends_in_hole = hir.exprAt(last).kind == .Missing;
                    }
                    printer_list(file, printer, items);
                    if (ends_in_hole) printer.text.append(',') catch unreachable;
                    printer.text.append(']') catch unreachable;
                    bounds = PrintedBounds{ start: start, wraps: false };
                } else {
                    printer.gaps += 1;
                    bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                }
            },
            .Object properties => {
                const node = hir.exprAt(expression);
                if (properties.len == 0 || is_on_one_line(file, node.pos, node.end)) {
                    const wraps = printer.brace_would_open_block();
                    if (wraps) printer.text.append('(') catch unreachable;
                    const start = printer.text.items.len;
                    printer.text.append('{') catch unreachable;
                    let idx: u32 = 0;
                    while (idx < properties.len) : (idx += 1) {
                        const prop_id = hir.id_at(properties, @as(usize, idx));
                        printer.text.appendSlice(if (idx > 0) ", " else " ") catch unreachable;
                        printer_property(file, printer, prop_id);
                    }
                    printer.text.appendSlice(if (properties.len == 0) "}" else " }") catch unreachable;
                    bounds = PrintedBounds{ start: start, wraps: wraps };
                } else {
                    printer.gaps += 1;
                    bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
                }
            },
            else => {
                printer.gaps += 1;
                bounds = PrintedBounds{ start: printer.text.items.len, wraps: false };
            },
        }
    }

    const end = printer.text.items.len;
    if (bounds.wraps) printer.text.append(')') catch unreachable;
    const is_quoted = switch (kind) {
        .Dot => true,
        .Index => true,
        .Call => true,
        .New => true,
        .TaggedTemplate => true,
        .Yield y => y.star,
        .Assign asgn => asgn.op == null,
        .Unary un => un.op == .Delete,
        else => false,
    };
    if (is_quoted && printer.gaps == gaps_before && !printer.prints_functions()) {
        const span = TextSpan{ start: @as(u32, @intCast(bounds.start)), end: @as(u32, @intCast(end)) };
        printer.places.put(expression, span) catch unreachable;
    }
    const may_be_pattern = printer.purpose == .QuoteOfAssignedPattern && !bounds.wraps;
    if (may_be_pattern
        && printer.gaps == gaps_before
        && (kind == .Array || kind == .Object))
    {
        const place = TextSpan{ start: @as(u32, @intCast(bounds.start)), end: @as(u32, @intCast(end)) };
        printer.places_of_patterns.assigned.put(expression, place) catch unreachable;
    }
}

/// Checks whether byte range `[start..end)` lies on a single source line using cached line bounds.
pub fn is_on_one_line(file: auto, start_u32: u32, end_u32: u32): bool {
    const text = file.hir.text;
    const start: usize = @as(usize, start_u32);
    const end: usize = @as(usize, end_u32);
    if (start > end || end > text.len) return false;
    let line = LineCache{ @"from": start, line_break: text.len };
    if (cached := file.quoted_sources.line) {
        if (cached.@"from" <= start && start <= cached.line_break) {
            line = cached;
        } else if (start < cached.@"from") {
            const offset = std.mem.indexOfScalar(u8, text[start..cached.@"from"], '\n');
            line = LineCache{
                @"from": start,
                line_break: if (offset != null) start + offset.? else cached.line_break,
            };
        } else {
            const offset = std.mem.indexOfScalar(u8, text[start..], '\n');
            line = LineCache{
                @"from": start,
                line_break: if (offset != null) start + offset.? else text.len,
            };
        }
    } else {
        const offset = std.mem.indexOfScalar(u8, text[start..], '\n');
        line = LineCache{ @"from": start, line_break: if (offset != null) start + offset.? else text.len };
    }
    file.quoted_sources.line = line;
    return end <= line.line_break;
}

/// Unwraps synthetic compiler wrappers to reach the originally written expression.
pub fn skip_to_written_expression(file: auto, expression: ExprId): ExprId {
    const written = expression_mod.skip_type_syntax(file, expression);
    return switch (file.hir.exprAt(written).kind) {
        .Cond => load_test_names.skip_to_written_use(file.hir, file.queries, written),
        .Dot => load_objects.written_name_of_prototype(file.hir, written) ?? written,
        .Binary bin => blk: {
            if (file.hir.copied_factory_of(written) != null) break :blk bin.right;
            if (bin.op == .Comma
                && file.hir.exprAt(bin.left).pos == file.hir.exprAt(bin.left).end
                && written_name_of_hoisted_import(file, bin.right) != null)
            {
                break :blk bin.right;
            }
            break :blk written;
        },
        else => written,
    };
}

/// Returns the original written identifier slice when `expression` reads a hoisted test import.
pub fn written_name_of_hoisted_import(file: auto, expression: ExprId): ([]const u8)? {
    if (!file.inputs.options.runs_tests) return null;
    const hir = file.hir;
    const written = hir.exprAt(expression);
    let namespace = expression;
    switch (written.kind) {
        .Dot dot => {
            const obj_node = hir.exprAt(dot.obj);
            if (obj_node.pos == written.pos && obj_node.end == written.end) namespace = dot.obj;
        },
        else => {},
    }
    switch (hir.exprAt(namespace).kind) {
        .Ident name => {
            if (load_hoisted.is_namespace_of_hoisted_import(file.queries.atom_bytes(name))) {
                const start: usize = @as(usize, written.pos);
                const end: usize = @as(usize, written.end);
                if (start <= end && end <= hir.text.len) return hir.text[start..end];
            }
        },
        else => {},
    }
    return null;
}

fn is_printed(file: auto, expression: ExprId): bool {
    const written = file.hir.exprAt(expression);
    return switch (written.kind) {
        .Array => is_on_one_line(file, written.pos, written.end),
        .Object => is_on_one_line(file, written.pos, written.end),
        .Fn fn_id => switch (file.hir.fnAt(fn_id).body) {
            .Expr => true,
            .Block statements => statements.len == 0,
            .None => false,
        },
        .Class => false,
        .Jsx => false,
        .JsxText => false,
        .ImportCall => false,
        .PrivateIdentifier => false,
        else => true,
    };
}

fn expression_around(file: auto, expression: ExprId): ExprId? {
    return switch (file.bound.parent_of_expr(expression)) {
        .Expr around => around,
        .Prop prop_id => file.bound.prop_owner_opt(prop_id),
        .PropKey prop_id => file.bound.prop_owner_opt(prop_id),
        .FnBody fn_id => switch (file.bound.fn_owner(fn_id)) {
            .Expr around => around,
            else => null,
        },
        else => null,
    };
}

fn outermost_printed_expression_around(file: auto, expression: ExprId): ExprId {
    let outermost = expression;
    while (around := expression_around(file, outermost)) {
        if (!is_printed(file, around)) break;
        outermost = around;
    }
    return outermost;
}

/// Checks whether source quoting is enabled for this compilation unit.
pub fn should_quote_source(file: auto): bool {
    return !file.inputs.options.obfuscates && file.inputs.options.embeds_function_source;
}

/// Returns false if the callee is always a declared program function that never fails via tail call.
pub fn may_callee_fail(file: auto, call_site: auto): bool {
    const fn_key_opt = find_declared_callee(file, file.file, call_site);
    if (fn_key_opt == null) return true;
    const fn_key = fn_key_opt.?;
    if (cached := file.quoted_sources.fails_after_tail_call.get(fn_key)) return cached;
    const fails = may_fail_after_tail_call(file, fn_key);
    file.quoted_sources.fails_after_tail_call.put(fn_key, fails) catch unreachable;
    return fails;
}

/// Bounded graph traversal checking whether a strict function may fail through a tail call.
fn may_fail_after_tail_call(file: auto, start_fn: FileFnKey): bool {
    const MAX_FUNCTIONS: usize = 32;
    const files = file.queries.files();
    let functions_queue = FunctionWorkQueue.init(file.allocator);
    functions_queue.push(start_fn);
    let index: usize = 0;
    while (index < functions_queue.len()) {
        const current = functions_queue.items.items[index];
        index += 1;
        const hir = files.hir(current.file);
        const bound = files.bound(current.file);
        const written = hir.fnAt(current.function);
        if (!written.is_strict() || written.flags.intersects_async_or_generator()) continue;
        let ends = ExprWorkStack.init(file.allocator);
        switch (written.body) {
            .Expr body => ends.push(body),
            .Block => {
                const returns = bound.fn_returns(current.function);
                let ret_i: u32 = 0;
                while (ret_i < returns.len) : (ret_i += 1) {
                    const stmt = bound.id_at(returns, @as(usize, ret_i));
                    switch (hir.stmtAt(stmt).kind) {
                        .Return val => { if (!hir.is_expr_none(val)) ends.push(val); },
                        else => {},
                    }
                }
            },
            .None => return true,
        }
        while (raw_end := ends.pop()) {
            const end_expr = hir.skip_type_assertions(raw_end);
            let call_site = undefined;
            switch (hir.exprAt(end_expr).kind) {
                .Call site_id => call_site = hir.callAt(site_id),
                .TaggedTemplate => return true,
                .Cond cond => {
                    const branches = hir.branches(cond.branches);
                    ends.push(branches.yes);
                    ends.push(branches.no);
                    continue;
                },
                .Binary bin => {
                    if (bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma) {
                        ends.push(bin.right);
                    }
                    continue;
                },
                else => continue,
            }
            if (callee := find_declared_callee(file, current.file, call_site)) {
                if (functions_queue.contains(callee)) {
                    // Already queued or visited.
                } else if (functions_queue.len() < MAX_FUNCTIONS) {
                    functions_queue.push(callee);
                } else { return true; }
            } else { return true; }
        }
    }
    return false;
}

fn find_declared_callee(file: auto, file_id: FileId, call_site: auto): FileFnKey? {
    const files = file.queries.files();
    const hir = files.hir(file_id);
    const bound = files.bound(file_id);
    const callee = hir.skip_type_assertions(call_site.callee);
    if (hir.exprAt(callee).kind != .Ident) return null;
    const named = switch (bound.binding(callee)) {
        .Symbol sym => sym,
        else => return null,
    };
    const modules = file.inputs.modules;
    const variable = switch (modules.import_binding(file_id, named)) {
        .Local => SymRef{ file: file_id, id: named },
        .Variable v => SymRef{ file: v.file, id: v.id },
        else => return null,
    };
    let has_spread = false;
    let arg_i: u32 = 0;
    while (arg_i < call_site.args.len) : (arg_i += 1) {
        const arg = hir.id_at(call_site.args, @as(usize, arg_i));
        if (hir.exprAt(arg).kind == .Spread) {
            has_spread = true;
            break;
        }
    }
    const is_known = !has_spread
        && bound.dynamic_lookup_scope_expr(callee) == null
        && file.inputs.sources.kind(variable.file) == .Program
        && !modules.is_replaceable(variable);
    const target_hir = files.hir(variable.file);
    const target_bound = files.bound(variable.file);
    if (!is_known
        || !target_bound.is_stable_binding(variable.id)
        || target_bound.initial_state(variable.id) == .Undefined)
    {
        return null;
    }
    const fn_opt = target_bound.binding_initializer(target_hir, variable.id).function(target_hir);
    if (fn_opt == null) return null;
    const fn_id = fn_opt.?;
    if (target_hir.fnAt(fn_id).body == .None) return null;
    return FileFnKey{ file: variable.file, function: fn_id };
}

fn quote_known_evaluation_at(file: auto, position: u32, expression: ExprId) {
    const written = file.hir.exprAt(expression);
    const text_slice = file.hir.text[@as(usize, written.pos)..@as(usize, written.end)];
    const start: u32 = @as(u32, @intCast(file.quoted_sources.text.items.len));
    file.quoted_sources.text.appendSlice(text_slice) catch unreachable;
    const end: u32 = @as(u32, @intCast(file.quoted_sources.text.items.len));
    file.quoted_sources.quoted.append(QuotedSource{ position: position, start: start, end: end }) catch unreachable;
}

/// Records a quoted source entry at `position` for `expression`, printing on demand.
pub fn quote_at(file: auto, position: u32, raw_expr: ExprId) {
    if (file.is_in_known_evaluation(raw_expr)) {
        quote_known_evaluation_at(file, position, raw_expr);
        return;
    }
    const expression = skip_to_written_expression(file, raw_expr);
    let place = file.quoted_sources.places.get(expression);
    if (place == null) {
        const outermost = outermost_printed_expression_around(file, expression);
        if (file.quoted_sources.is_printed.items.len == 0) {
            const words = (file.hir.exprs.len + 63) / 64;
            file.quoted_sources.is_printed.appendNTimes(0, words) catch unreachable;
        }
        const word_idx = @as(usize, outermost) / 64;
        const bit_shift: u6 = @as(u6, @intCast(@as(usize, outermost) % 64));
        const bit: u64 = @as(u64, 1) << bit_shift;
        if ((file.quoted_sources.is_printed.items[word_idx] & bit) != 0) return;
        file.quoted_sources.is_printed.items[word_idx] |= bit;
        let is_statement = false;
        switch (file.bound.parent_of_expr(outermost)) {
            .Stmt stmt_id => { is_statement = file.hir.stmtAt(stmt_id).kind == .Expr; },
            else => {},
        }
        let printer = PrinterState.from_quoted_sources(
            file.allocator,
            &file.quoted_sources,
            file.inputs.options.removable.minifies_syntax(),
        );
        if (is_statement) printer.start_of_statement = printer.start;
        printer_expression(file, &printer, outermost, .Lowest, Around.plain());
        const printed = printer.finish();
        * = file.quoted_sources.keep(move printed);
        place = file.quoted_sources.places.get(expression);
    }
    if (span := place) {
        file.quoted_sources.quoted.append(QuotedSource{
            position: position,
            start: span.start,
            end: span.end,
        }) catch unreachable;
    }
}

fn find_expression_quoted_for_member(file: auto, access: ExprId): ExprId {
    let operand = access;
    while (true) {
        const parent = file.bound.parent_of_expr(operand);
        const around = switch (parent) {
            .Expr a => a,
            else => break,
        };
        if (file.hir.type_assertion_operand(around) == operand) {
            operand = around;
            continue;
        }
        switch (file.hir.exprAt(around).kind) {
            .Assign asgn => {
                if (asgn.op == null && asgn.target == operand) return around;
                break;
            },
            .Unary un => {
                if (un.op == .Delete) return around;
                break;
            },
            else => break,
        }
    }
    return access;
}

/// Computes the reported source position of a binary operator expression.
pub fn operator_position_of(file: auto, binary: ExprId): u32 {
    const hir = file.hir;
    const node = hir.exprAt(binary);
    switch (node.kind) {
        .Binary bin => {
            const right_kind = hir.exprAt(bin.right).kind;
            const is_simple = right_kind == .Ident
                || right_kind == .This
                || right_kind == .String
                || right_kind == .Number;
            if (is_simple && !file.shares_last_token(binary)) return hir.exprAt(bin.right).pos;
            const from_pos = hir.end_of_expr(bin.left);
            const right_start = hir.start_of_expr(bin.right);
            if (from_pos <= right_start && @as(usize, right_start) <= hir.text.len) {
                const between = hir.text[@as(usize, from_pos)..@as(usize, right_start)];
                if (written := std.mem.indexOf(u8, between, level_and_text_of(bin.op).text)) return from_pos + @as(u32, @intCast(written));
            }
            return node.pos;
        },
        else => return node.pos,
    }
}

fn array_pattern_position(file: auto, pat_id: PatId): u32 {
    const hir = file.hir;
    const parent = file.bound.pat_parent_at(pat_id);
    switch (parent) {
        .Prop prop_info => {
            if (hir.runtime_binding_key(prop_info.property) == .Name) return hir.patPropAt(prop_info.property).pos;
        },
        .Var declaration => { if (start := start_of_declarations(file, declaration)) return start; },
        else => {},
    }
    return hir.patAt(pat_id).pos;
}

fn start_of_declarations(file: auto, declaration: VarDeclId): u32? {
    const hir = file.hir;
    const bound = file.bound;
    const statement = bound.var_stmt_at(declaration);
    const declarations = switch (hir.stmtAt(statement).kind) {
        .Var decls => decls,
        else => return null,
    };
    const is_list_element = switch (bound.parent_of_stmt(statement)) {
        .Stmt parent => hir.stmtAt(parent).kind == .Block,
        .FnBody => true,
        .File => true,
        else => false,
    };
    const start = hir.stmtAt(statement).start;
    let may_be_joined = false;
    if (declaration > 0) {
        const before = hir.varDeclAt(declaration - 1);
        const cur = hir.varDeclAt(declaration);
        if (before.kind == cur.kind
            && before.loc.end <= start
            && @as(usize, start) <= hir.text.len)
        {
            const between = hir.text[@as(usize, before.loc.end)..@as(usize, start)];
            let first_non_ws: u8? = null;
            for (b of between) {
                if (!std.ascii.isWhitespace(b) && b != ';') {
                    first_non_ws = b;
                    break;
                }
            }
            may_be_joined = first_non_ws == null || first_non_ws == '/';
        }
    }
    if (is_list_element
        && !may_be_joined
        && declarations.len > 0
        && hir.id_at(declarations, 0) == declaration)
    {
        return start;
    }
    return null;
}

fn move_out_of_copies(file: auto, quoted: []QuotedSource) {
    if (file.hir.copied_factories.len != 0) {
        for (*q of quoted) {
            q.position = file.hir.written_position(q.position);
        }
    }
}

/// Extracts quoted sources accumulated in a file part and resets the file buffer.
pub fn take_quoted_in_part(file: auto): QuotedInPart {
    let part = QuotedInPart.init(file.allocator);
    std.mem.swap(std.array_list.Managed(u8), &part.text, &file.quoted_sources.text);
    std.mem.swap(std.array_list.Managed(QuotedSource), &part.quoted, &file.quoted_sources.quoted);
    file.quoted_sources.~init();
    file.quoted_sources = QuotedSources.init(file.allocator);
    move_out_of_copies(file, part.quoted.items);
    const empty_ctx: void = undefined;
    std.mem.sort(QuotedSource, part.quoted.items, empty_ctx, quoted_source_less_than);
    return part;
}

/// Appends quoted sources collected from another lowered part into `file.quoted_sources`.
pub fn add_quoted_in_part(file: auto, move part: QuotedInPart) {
    const start: u32 = @as(u32, @intCast(file.quoted_sources.text.items.len));
    file.quoted_sources.text.appendSlice(part.text.items) catch unreachable;
    for (q of part.quoted.items) {
        file.quoted_sources.quoted_in_parts.append(QuotedSource{
            position: q.position,
            start: q.start + start,
            end: q.end + start,
        }) catch unreachable;
    }
}

/// Finalizes, merges, and deduplicates all quoted sources for the lowered file.
pub fn take_quoted_sources(file: auto): TakenQuotedSources {
    let text = std.array_list.Managed(u8).init(file.allocator);
    let quoted = std.array_list.Managed(QuotedSource).init(file.allocator);
    let quoted_in_parts = std.array_list.Managed(QuotedSource).init(file.allocator);
    defer quoted_in_parts.deinit();

    std.mem.swap(std.array_list.Managed(u8), &text, &file.quoted_sources.text);
    std.mem.swap(std.array_list.Managed(QuotedSource), &quoted, &file.quoted_sources.quoted);
    std.mem.swap(
        std.array_list.Managed(QuotedSource),
        &quoted_in_parts,
        &file.quoted_sources.quoted_in_parts,
    );
    file.quoted_sources.~init();
    file.quoted_sources = QuotedSources.init(file.allocator);

    move_out_of_copies(file, quoted.items);
    const empty_ctx: void = undefined;
    std.mem.sort(QuotedSource, quoted.items, empty_ctx, quoted_source_less_than);
    if (quoted_in_parts.items.len != 0) {
        let merged = merge_by_position(file.allocator, quoted.items, &quoted_in_parts);
        quoted.deinit();
        quoted = move merged;
    }
    defer quoted.deinit();

    let kept = std.array_list.Managed(QuotedSource).initCapacity(
        file.allocator,
        quoted.items.len,
    ) catch unreachable;
    let index: usize = 0;
    while (index < quoted.items.len) {
        const first = quoted.items[index];
        let earliest = first;
        let is_one_text = true;
        const first_text = text.items[@as(usize, first.start)..@as(usize, first.end)];
        index += 1;
        while (index < quoted.items.len && quoted.items[index].position == first.position) {
            const next = quoted.items[index];
            const next_text = text.items[@as(usize, next.start)..@as(usize, next.end)];
            is_one_text = is_one_text && std.mem.eql(u8, next_text, first_text);
            if (next.start < earliest.start) earliest = next;
            index += 1;
        }
        if (is_one_text) kept.append(earliest) catch unreachable;
    }
    return TakenQuotedSources{ quoted: move kept, text: move text };
}

/// Appends the printed identifier name for `identifier` into `text`.
pub fn append_identifier(file: auto, identifier: ExprId, name: Atom, text: *std.array_list.Managed(u8)) {
    if (!file.append_short_binding_name(file.bound.binding(identifier), text)) {
        append_printed_name(
            load_test_names.written_name_of_local(file.queries.atom_bytes(name)),
            text,
        );
    }
}

fn append_written_identifier(
    file: auto,
    identifier: ExprId,
    written: []const u8,
    text: *std.array_list.Managed(u8),
) {
    if (!file.append_short_binding_name(file.bound.binding(identifier), text)) {
        append_printed_name(written, text);
    }
}

/// Quotes `expression` at the current lowering position if source quoting is enabled.
pub fn quote_if_next_fails(lowering: auto, expression: ExprId) {
    if (should_quote_source(lowering.file)) {
        const position = lowering.position();
        quote_at(lowering.file, position, expression);
    }
}

/// Quotes a call expression if its callee may throw or fail through a tail call.
pub fn quote_call_if_callee_fails(lowering: auto, call_expr: ExprId, site: auto) {
    if (should_quote_source(lowering.file) && may_callee_fail(lowering.file, site)) {
        quote_if_next_fails(lowering, call_expr);
    }
}

/// Sets the error position at a member access base and quotes the enclosing expression.
pub fn report_at_member(lowering: auto, access: ExprId) {
    const pair = lowering.file.hir.member_key(access).?;
    const object = pair[0];
    lowering.set_position(lowering.file.last_token_position_of(object));
    const reads_import = written_name_of_hoisted_import(lowering.file, access) != null;
    if (should_quote_source(lowering.file) && !reads_import) {
        const quoted = find_expression_quoted_for_member(lowering.file, access);
        quote_if_next_fails(lowering, quoted);
    }
}

/// Sets the error position at a `delete` member access and quotes the deletion.
pub fn report_at_deletion(lowering: auto, access: ExprId) {
    const pair = lowering.file.hir.member_key(access).?;
    const object = pair[0];
    const reported = if (lowering.file.shares_last_token(access)) object else access;
    lowering.set_position(lowering.file.last_token_position_of(reported));
    if (should_quote_source(lowering.file)) {
        const quoted = find_expression_quoted_for_member(lowering.file, access);
        quote_if_next_fails(lowering, quoted);
    }
}

/// Sets the error position at a binary operator and quotes the binary expression.
pub fn report_at_operator(lowering: auto, binary: ExprId) {
    lowering.set_position(operator_position_of(lowering.file, binary));
    quote_if_next_fails(lowering, binary);
}

/// Quotes the header of a `for-of` loop (`<lhs> of <subject>`).
pub fn quote_head_of_loop_if_next_fails(lowering: auto, left: StmtId, subject: ExprId) {
    const position = lowering.position();
    if (!should_quote_source(lowering.file)) return;
    const hir = lowering.file.hir;
    let printer = PrinterState.from_quoted_sources(
        lowering.file.allocator,
        &lowering.file.quoted_sources,
        lowering.file.inputs.options.removable.minifies_syntax(),
    );
    switch (hir.stmtAt(left).kind) {
        .Var declarations => {
            if (declarations.len > 0) {
                const decl_id = hir.id_at(declarations, 0);
                const decl = hir.varDeclAt(decl_id);
                if (hir.patAt(decl.pat).kind != .Ident) {
                    const kw = switch (decl.kind) {
                        .Var => "var ",
                        .Let => "let ",
                        .Const => "const ",
                        .Using => "using ",
                        .AwaitUsing => "await using ",
                    };
                    printer.text.appendSlice(kw) catch unreachable;
                }
                printer_pattern(lowering.file, &printer, decl.pat);
            } else { printer.gaps += 1; }
        },
        .Expr target => { printer_expression(lowering.file, &printer, target, .Postfix, Around.plain()); },
        else => printer.gaps += 1,
    }
    printer.text.appendSlice(" of ") catch unreachable;
    printer_expression(lowering.file, &printer, subject, .Comma, Around.plain());
    const printed = printer.finish();
    if (span := lowering.file.quoted_sources.keep(move printed)) {
        lowering.file.quoted_sources.quoted.append(QuotedSource{
            position: position,
            start: span.start,
            end: span.end,
        }) catch unreachable;
    }
}

/// Quotes a destructuring binding pattern at its array-pattern error position.
pub fn quote_pattern_if_next_fails(lowering: auto, pat_id: PatId) {
    lowering.set_position(array_pattern_position(lowering.file, pat_id));
    if (place := lowering.file.quoted_sources.places_of_patterns.bound.get(pat_id)) {
        quote_failing_place(lowering, place);
        return;
    }
    const position = lowering.position();
    if (!should_quote_source(lowering.file)) return;
    let printer = PrinterState.from_quoted_sources(
        lowering.file.allocator,
        &lowering.file.quoted_sources,
        lowering.file.inputs.options.removable.minifies_syntax(),
    );
    printer_pattern(lowering.file, &printer, pat_id);
    const printed = printer.finish();
    if (span := lowering.file.quoted_sources.keep(move printed)) {
        lowering.file.quoted_sources.quoted.append(QuotedSource{
            position: position,
            start: span.start,
            end: span.end,
        }) catch unreachable;
    }
}

/// Quotes an assignment destructuring pattern at its expression start position.
pub fn quote_assigned_pattern_if_next_fails(lowering: auto, pattern: ExprId) {
    lowering.set_position(lowering.file.hir.exprAt(pattern).pos);
    if (place := lowering.file.quoted_sources.places_of_patterns.assigned.get(pattern)) {
        quote_failing_place(lowering, place);
        return;
    }
    const position = lowering.position();
    if (!should_quote_source(lowering.file)) return;
    let printer = PrinterState.from_quoted_sources(
        lowering.file.allocator,
        &lowering.file.quoted_sources,
        lowering.file.inputs.options.removable.minifies_syntax(),
    );
    printer.purpose = .QuoteOfAssignedPattern;
    printer_expression(lowering.file, &printer, pattern, .Assign, Around.plain());
    const printed = printer.finish();
    if (span := lowering.file.quoted_sources.keep(move printed)) {
        lowering.file.quoted_sources.quoted.append(QuotedSource{
            position: position,
            start: span.start,
            end: span.end,
        }) catch unreachable;
    }
}

fn quote_failing_place(lowering: auto, place: TextSpan) {
    const position = lowering.position();
    lowering.file.quoted_sources.quoted.append(QuotedSource{
        position: position,
        start: place.start,
        end: place.end,
    }) catch unreachable;
}

/// Appends a JS-quoted string literal (allowing backtick templates when cheaper).
pub fn append_printed_string(text: []const u8, printed: *std.array_list.Managed(u8)) {
    append_string_literal(text, true, printed);
}

fn append_string_literal(text: []const u8, may_be_template: bool, printed: *std.array_list.Managed(u8)) {
    let single_cost: usize = 0;
    let double_cost: usize = 0;
    let backtick_cost: usize = 0;
    const scan_len = @min(text.len, 1024);
    let idx: usize = 0;
    while (idx < scan_len) : (idx += 1) {
        const byte = text[idx];
        switch (byte) {
            '\'' => single_cost += 1,
            '"' => double_cost += 1,
            '`' => backtick_cost += 1,
            '\n' => {
                single_cost += 1;
                double_cost += 1;
            },
            '\\' => {
                idx += 1;
            },
            '$' => {
                if (idx + 1 < text.len && text[idx + 1] == '{') {
                    backtick_cost += 1;
                }
            },
            else => {},
        }
    }
    const min_sd = @min(single_cost, double_cost);
    const quote: u8 = if (may_be_template && backtick_cost < min_sd)
        '`'
    else if (single_cost < double_cost)
        '\''
    else
        '"';
    printed.append(quote) catch unreachable;
    write_pre_quoted_string(text, printed, quote);
    printed.append(quote) catch unreachable;
}

/// Escapes UTF-8 `text` for inclusion inside JS quotes (`'`, `"`, or `` ` ``).
fn write_pre_quoted_string(text: []const u8, out: *std.array_list.Managed(u8), quote: u8) {
    let idx: usize = 0;
    while (idx < text.len) : (idx += 1) {
        const b = text[idx];
        if (b == quote) {
            out.append('\\') catch unreachable;
            out.append(quote) catch unreachable;
        } else if (b == '\\') {
            out.appendSlice("\\\\") catch unreachable;
        } else if (b == '\n') {
            if (quote == '`') {
                out.append('\n') catch unreachable;
            } else { out.appendSlice("\\n") catch unreachable; }
        } else if (b == '\r') {
            out.appendSlice("\\r") catch unreachable;
        } else if (b == '\t') {
            out.appendSlice("\\t") catch unreachable;
        } else if (b == 0) {
            out.appendSlice("\\0") catch unreachable;
        } else if (quote == '`' && b == '$' && idx + 1 < text.len && text[idx + 1] == '{') {
            out.appendSlice("\\$") catch unreachable;
        } else if (b < 0x20) {
            let hex_buf: [4]u8 = undefined;
            const hex_slice = std.fmt.bufPrint(&hex_buf, "\\x{X:0>2}", .{b}) catch unreachable;
            out.appendSlice(hex_slice) catch unreachable;
        } else { out.append(b) catch unreachable; }
    }
}

/// Appends a JS identifier name, escaping non-ASCII code points as `\u{...}`.
pub fn append_printed_name(name: []const u8, printed: *std.array_list.Managed(u8)) {
    if (is_all_ascii(name)) {
        printed.appendSlice(name) catch unreachable;
        return;
    }
    let idx: usize = 0;
    while (idx < name.len) {
        const first = name[idx];
        if (first < 0x80) {
            printed.append(first) catch unreachable;
            idx += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(first) catch 1;
        if (idx + seq_len <= name.len) {
            const cp = std.unicode.utf8Decode(name[idx..idx + seq_len]) catch 0xFFFD;
            let buf: [16]u8 = undefined;
            const escaped = std.fmt.bufPrint(&buf, "\\u{{{x}}}", .{cp}) catch unreachable;
            printed.appendSlice(escaped) catch unreachable;
            idx += seq_len;
        } else {
            let buf: [16]u8 = undefined;
            const escaped = std.fmt.bufPrint(&buf, "\\u{{{x}}}", .{@as(u32, first)}) catch unreachable;
            printed.appendSlice(escaped) catch unreachable;
            idx += 1;
        }
    }
}

/// Appends regex source bytes, escaping non-ASCII code points as UTF-16 `\uXXXX` sequences.
fn append_escaped_regex_bytes(slice: []const u8, printed: *std.array_list.Managed(u8), gaps: *u32) {
    let idx: usize = 0;
    while (idx < slice.len) {
        const first = slice[idx];
        if (first < 0x80) {
            printed.append(first) catch unreachable;
            idx += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(first) catch 0;
        if (seq_len == 0 || idx + seq_len > slice.len) {
            gaps.* += 1;
            idx += 1;
            continue;
        }
        const cp_opt = std.unicode.utf8Decode(slice[idx..idx + seq_len]) catch null;
        idx += seq_len;
        if (cp := cp_opt) {
            context_mod.pop_unpaired_backslash(printed);
            if (cp <= 0xFFFF) {
                let buf: [8]u8 = undefined;
                const esc = std.fmt.bufPrint(&buf, "\\u{X:0>4}", .{cp}) catch unreachable;
                printed.appendSlice(esc) catch unreachable;
            } else {
                const adj: u32 = cp - 0x10000;
                const hi: u16 = @as(u16, @intCast(0xD800 + (adj >> 10)));
                const lo: u16 = @as(u16, @intCast(0xDC00 + (adj & 0x3FF)));
                let buf: [16]u8 = undefined;
                const esc = std.fmt.bufPrint(&buf, "\\u{X:0>4}\\u{X:0>4}", .{ hi, lo }) catch unreachable;
                printed.appendSlice(esc) catch unreachable;
            }
        } else { gaps.* += 1; }
    }
}

/// Returns exponent `4..=9` if `n` is an exact power of 10 in `1e4..=1e9`.
fn pow10_exp_1e4_to_1e9(n: u64): u8? {
    return switch (n) {
        10_000 => 4,
        100_000 => 5,
        1_000_000 => 6,
        10_000_000 => 7,
        100_000_000 => 8,
        1_000_000_000 => 9,
        else => null,
    };
}

/// Formats the shortest JS numeric literal for minified function printing when shorter than decimal.
fn shortest_number_literal(buf: *[64]u8, number: f64): ([]const u8)? {
    const max_safe: f64 = @as(f64, @floatFromInt(std.math.maxInt(u64) >> 12));
    if (number >= 0.0 && number == @trunc(number) && number < max_safe) {
        const int_val: u64 = @as(u64, @intFromFloat(number));
        if (exp := pow10_exp_1e4_to_1e9(int_val)) {
            const zero_ch: u8 = '0';
            buf[0] = '1';
            buf[1] = 'e';
            buf[2] = zero_ch + exp;
            return buf[0..3];
        }
    }
    return null;
}

/// Appends a formatted JS number literal to `printed`.
pub fn append_printed_number(number: f64, printed: *std.array_list.Managed(u8)) {
    const max_int_f64: f64 = @as(f64, @floatFromInt(std.math.maxInt(u64) >> 12));
    const is_integer = number == @trunc(number) && number < max_int_f64 && !std.math.signbit(number);
    if (is_integer) {
        const as_u64: u64 = @as(u64, @intFromFloat(number));
        if (exp := pow10_exp_1e4_to_1e9(as_u64)) {
            const one_ch: u8 = '1';
            const e_ch: u8 = 'e';
            const zero_ch: u8 = '0';
            const sci: [3]u8 = [ one_ch, e_ch, zero_ch + exp ];
            printed.appendSlice(&sci) catch unreachable;
            return;
        }
        append_digits(as_u64, printed);
        return;
    }
    let buf: [64]u8 = undefined;
    if (number > 0.0 && (number < 1.0e-6 || number >= 1.0e21)) {
        const formatted = std.fmt.bufPrint(&buf, "{e}", .{number}) catch unreachable;
        printed.appendSlice(formatted) catch unreachable;
    } else {
        const formatted = std.fmt.bufPrint(&buf, "{d}", .{number}) catch unreachable;
        printed.appendSlice(formatted) catch unreachable;
    }
}

fn append_digits(start_number: u64, printed: *std.array_list.Managed(u8)) {
    let number = start_number;
    let digits: [20]u8 = undefined;
    let first: usize = digits.len;
    while (true) {
        first -= 1;
        digits[first] = '0' + @as(u8, @intCast(number % 10));
        number /= 10;
        if (number == 0) break;
    }
    printed.appendSlice(digits[first..]) catch unreachable;
}
