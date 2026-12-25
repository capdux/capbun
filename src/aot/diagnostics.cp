// Source: bun-v1.5.0 src/aot/diagnostics.rs | Eco: decouple

import shared from "./diagnostics/shared.cp";
import sink from "./diagnostics/sink.cp";
import ignore_comments_mod from "./diagnostics/ignore_comments.cp";
import diag_codes from "./diagnostic_codes.cp";

pub const Severity = shared.Severity;
pub const Category = shared.Category;
pub const InternalError = shared.InternalError;
pub const Code = diag_codes.Code;
pub const Log = sink.Log;
pub const Msg = sink.Msg;
pub const Entry = sink.Entry;
pub const DriverDiagnostic = sink.DriverDiagnostic;
pub const IgnoreComment = ignore_comments_mod.IgnoreComment;
pub const IgnoreCommentOptions = ignore_comments_mod.IgnoreCommentOptions;
pub const COMPILER_DIAGNOSTIC_CLASS: u8 = sink.COMPILER_DIAGNOSTIC_CLASS;

pub struct Span {
    file: u32,
    start: u32,
    end: u32,

    static fn ofRange(file: u32, start: u32, end: u32): Span { return Span{ file: file, start: start, end: end }; }
    fn order(other: Span): std.math.Order {
        const f = std.math.order(_.file, other.file);
        if (f != .eq) return f;
        const s = std.math.order(_.start, other.start);
        return if (s != .eq) s else std.math.order(_.end, other.end);
    }
    fn eql(other: Span): bool { return _.file == other.file && _.start == other.start && _.end == other.end; }
}

pub struct SourcePosition {
    path: std.array_list.Managed(u8),
    line: u32,
    column: u32,
    ~init() { _.path.deinit(); }

    fn order(other: SourcePosition): std.math.Order {
        const p = std.mem.order(u8, _.path.items, other.path.items);
        if (p != .eq) return p;
        const l = std.math.order(_.line, other.line);
        return if (l != .eq) l else std.math.order(_.column, other.column);
    }
}

pub struct Diagnostic {
    code: Code,
    severity: Severity,
    span: Span?,
    arguments: std.array_list.Managed(std.array_list.Managed(u8)),
    related: std.array_list.Managed(Diagnostic),

    static fn init(allocator: std.mem.Allocator, code: Code, span: Span?, arguments: []const []const u8): Diagnostic! {
        let owned_args = toOwnedArguments(allocator, arguments)?;
        return Diagnostic{
            code: code, severity: code.severity(), span: span,
            arguments: move owned_args,
            related: std.array_list.Managed(Diagnostic).init(allocator),
        };
    }

    ~init() {
        for (*a of _.arguments.items) a.deinit();
        _.arguments.deinit();
        for (*r of _.related.items) r.~init();
        _.related.deinit();
    }
}

pub fn toOwnedArguments(allocator: std.mem.Allocator, arguments: []const []const u8): std.array_list.Managed(std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    for (arg of arguments) {
        let copy = std.array_list.Managed(u8).init(allocator);
        copy.appendSlice(arg)?;
        out.append(move copy)?;
    }
    return move out;
}

pub struct Int32FlowExpr {
    start: u32,
    text: std.array_list.Managed(u8),
    advice: std.array_list.Managed(u8),
    is_any: bool,
    ~init() { _.text.deinit(); _.advice.deinit(); }
}

pub union(enum) Int32FlowValue {
    Expression: Int32FlowExpr,
    PatternTarget: std.array_list.Managed(u8),
    SpreadArgument: void,

    ~init() {
        switch (_) {
            .Expression => |*expr| expr.~init(),
            .PatternTarget => |*pat| pat.deinit(),
            .SpreadArgument => {},
        }
    }
}

pub struct Int32Flow {
    file: u32,
    position: u32,
    subject: std.array_list.Managed(u8),
    value: Int32FlowValue,
    ~init() { _.subject.deinit(); _.value.~init(); }
}

pub struct DiagnosticBuffer {
    allocator: std.mem.Allocator,
    diagnostics: std.array_list.Managed(Diagnostic),
    int32_flows: std.array_list.Managed(Int32Flow),

    static fn init(allocator: std.mem.Allocator): DiagnosticBuffer {
        return DiagnosticBuffer{
            allocator: allocator,
            diagnostics: std.array_list.Managed(Diagnostic).init(allocator),
            int32_flows: std.array_list.Managed(Int32Flow).init(allocator),
        };
    }

    ~init() {
        for (*d of _.diagnostics.items) d.~init();
        _.diagnostics.deinit();
        for (*f of _.int32_flows.items) f.~init();
        _.int32_flows.deinit();
    }

    fn report(*_, code: Code, span: Span, arguments: []const []const u8)! {
        const diag = Diagnostic.init(_.allocator, code, span, arguments)?;
        _.push(move diag)?;
    }

    fn push(*_, move diagnostic: Diagnostic)! { _.diagnostics.append(move diagnostic)?; }

    fn leaveOutErrors(*_, is_refused: *const fn (u32): bool) {
        let write_idx: usize = 0;
        for (read_idx of 0.._.diagnostics.items.len) {
            const item = _.diagnostics.items[read_idx];
            let drop_it = false;
            if (item.severity == .Error) {
                if (sp := item.span) { if (is_refused(sp.file)) drop_it = true; }
            }
            if (drop_it) { _.diagnostics.items[read_idx].~init(); continue; }
            if (write_idx != read_idx) _.diagnostics.items[write_idx] = _.diagnostics.items[read_idx];
            write_idx += 1;
        }
        _.diagnostics.shrinkRetainingCapacity(write_idx);
    }

    fn addInt32Flow(*_, move flow: Int32Flow)! { _.int32_flows.append(move flow)?; }

    fn append(*_, move other: DiagnosticBuffer)! {
        let owned = move other;
        defer owned.~init();
        for (d of owned.diagnostics.items) _.diagnostics.append(d)?;
        owned.diagnostics.clearRetainingCapacity();
        for (f of owned.int32_flows.items) _.int32_flows.append(f)?;
        owned.int32_flows.clearRetainingCapacity();
    }

    fn hasErrors(): bool {
        for (d of _.diagnostics.items) { if (d.severity == .Error) return true; }
        return false;
    }

    fn isEmpty(): bool { return _.diagnostics.items.len == 0; }
}

pub struct FileDiagnostic {
    code: Code,
    severity: Severity,
    start: u32,
    end: u32,
    arguments: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator, code: Code, start: u32, end: u32, arguments: []const []const u8): FileDiagnostic! {
        let owned_args = toOwnedArguments(allocator, arguments)?;
        return FileDiagnostic{ code: code, severity: code.severity(), start: start, end: end, arguments: move owned_args };
    }

    ~init() { for (*a of _.arguments.items) a.deinit(); _.arguments.deinit(); }

    fn intoDiagnostic(move _, allocator: std.mem.Allocator, file: u32): Diagnostic {
        let self_owned = move _;
        let args = self_owned.arguments;
        self_owned.arguments = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        return Diagnostic{
            code: self_owned.code, severity: self_owned.severity,
            span: Span{ file: file, start: self_owned.start, end: self_owned.end },
            arguments: move args,
            related: std.array_list.Managed(Diagnostic).init(allocator),
        };
    }
}

pub struct LoadMessageLists {
    log: Log,
    internal_errors: std.array_list.Managed(InternalError),

    static fn init(allocator: std.mem.Allocator): LoadMessageLists {
        return LoadMessageLists{ log: Log.init(allocator), internal_errors: std.array_list.Managed(InternalError).init(allocator) };
    }

    ~init() { _.log.~init(); for (*ie of _.internal_errors.items) ie.~init(); _.internal_errors.deinit(); }
}

pub struct LoadMessages {
    allocator: std.mem.Allocator,
    mutex: std.Thread.Mutex,
    lists: LoadMessageLists,

    static fn init(allocator: std.mem.Allocator): LoadMessages {
        return LoadMessages{ allocator: allocator, mutex: std.Thread.Mutex{}, lists: LoadMessageLists.init(allocator) };
    }

    ~init() { _.lists.~init(); }

    fn reportInternalError(*_, move message: std.array_list.Managed(u8))! {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.lists.internal_errors.append(InternalError{ stage: 0, message: move message })?;
    }

    fn handOnTo(*_, heard: *LoadMessages)! {
        _.mutex.lock();
        let taken_errors = _.lists.internal_errors;
        _.lists.internal_errors = std.array_list.Managed(InternalError).init(_.allocator);
        let taken_msgs = _.lists.log.msgs;
        _.lists.log.msgs = std.array_list.Managed(Msg).init(_.allocator);
        const taken_err_count = _.lists.log.errors;
        const taken_warn_count = _.lists.log.warnings;
        _.lists.log.errors = 0;
        _.lists.log.warnings = 0;
        _.mutex.unlock();

        heard.mutex.lock();
        defer heard.mutex.unlock();
        heard.lists.log.errors += taken_err_count;
        heard.lists.log.warnings += taken_warn_count;
        for (m of taken_msgs.items) heard.lists.log.msgs.append(m)?;
        taken_msgs.deinit();
        for (ie of taken_errors.items) heard.lists.internal_errors.append(ie)?;
        taken_errors.deinit();
    }

    fn say(*_, log: *Log)! {
        if (log.msgs.items.len == 0 && log.warnings == 0 && log.errors == 0) return;
        _.mutex.lock();
        defer _.mutex.unlock();
        _.lists.log.errors += log.errors;
        _.lists.log.warnings += log.warnings;
        for (m of log.msgs.items) _.lists.log.msgs.append(m)?;
        log.msgs.clearRetainingCapacity();
        log.errors = 0;
        log.warnings = 0;
    }
}

pub fn newDriverDiagnostic(allocator: std.mem.Allocator, code: u32, category: Category, text: []const u8): DriverDiagnostic! {
    let text_buf = std.array_list.Managed(u8).init(allocator);
    text_buf.appendSlice(text)?;
    return DriverDiagnostic{
        code: code, category: category, text: move text_buf,
        path: std.array_list.Managed(u8).init(allocator),
        line: 0, column: 0, end_line: 0, end_column: 0, has_undefined_range: true,
    };
}

pub struct MissingAtLoadKey {
    path: std.array_list.Managed(u8),
    specifier: std.array_list.Managed(u8),
    ~init() { _.path.deinit(); _.specifier.deinit(); }
}

pub struct Diagnostics {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(Entry),
    internal_errors: std.array_list.Managed(InternalError),
    error_count: u32,
    missing_at_load: std.array_list.Managed(MissingAtLoadKey),
    int32_flows: std.array_list.Managed(Int32Flow),
    ignore_comments: std.array_list.Managed(IgnoreComment),
    withheld: std.array_list.Managed(Entry),
    /// The engine has run and nothing failed, so every warning of the build is here.
    has_run_to_end: bool,
    should_list_silenced: bool,

    static fn init(allocator: std.mem.Allocator): Diagnostics {
        return Diagnostics{
            allocator: allocator,
            entries: std.array_list.Managed(Entry).init(allocator),
            internal_errors: std.array_list.Managed(InternalError).init(allocator),
            error_count: 0,
            missing_at_load: std.array_list.Managed(MissingAtLoadKey).init(allocator),
            int32_flows: std.array_list.Managed(Int32Flow).init(allocator),
            ignore_comments: std.array_list.Managed(IgnoreComment).init(allocator),
            withheld: std.array_list.Managed(Entry).init(allocator),
            has_run_to_end: false,
            should_list_silenced: false,
        };
    }

    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        for (*ie of _.internal_errors.items) ie.~init();
        _.internal_errors.deinit();
        for (*m of _.missing_at_load.items) m.~init();
        _.missing_at_load.deinit();
        for (*f of _.int32_flows.items) f.~init();
        _.int32_flows.deinit();
        for (*ic of _.ignore_comments.items) ic.~init();
        _.ignore_comments.deinit();
        for (*w of _.withheld.items) w.~init();
        _.withheld.deinit();
    }

    fn hasErrors(): bool { return _.error_count > 0 || _.internal_errors.items.len > 0; }
    fn hasInternalErrors(): bool { return _.internal_errors.items.len > 0; }
    fn addInternalError(*_, move item: InternalError)! { _.internal_errors.append(move item)?; }

    fn addLoadMessages(*_, messages: *LoadMessages)! {
        messages.mutex.lock();
        defer messages.mutex.unlock();
        for (ie of messages.lists.internal_errors.items) _.internal_errors.append(ie)?;
        messages.lists.internal_errors.clearRetainingCapacity();
    }
}
