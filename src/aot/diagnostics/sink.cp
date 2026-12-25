// Source: bun-v1.5.0 src/aot/diagnostics/sink.rs | Eco: decouple

import shared from "./shared.cp";

pub const Severity = shared.Severity;
pub const Category = shared.Category;
pub const InternalError = shared.InternalError;

pub const MAX_PRINTED_SOURCE_BYTES: usize = 80;
pub const BUG_REPORT_REQUEST: []const u8 =
    "This is a bug in Bun. Please report it at https://github.com/oven-sh/bun/issues";
pub const COMPILER_DIAGNOSTIC_CLASS: u8 = 1;

pub enum MsgKind: u8 { Err, Warn, Note, Debug, Verbose }

pub enum Effect: u8 { StopsBuild, Warns, WithdrawsTrust, Dropped, InternalError }

pub enum FileOrigin: u8 {
    ProgramSource, TestedSource, ProgramJavaScript, Dependency, Runtime, EvaluatedText, NoFile,
}

pub struct Span {
    file: u32,
    start: u32,
    end: u32,

    fn order(other: Span): std.math.Order {
        const f = std.math.order(_.file, other.file);
        if (f != .eq) return f;
        const s = std.math.order(_.start, other.start);
        if (s != .eq) return s;
        return std.math.order(_.end, other.end);
    }
}

pub struct MsgLocation {
    file: std.array_list.Managed(u8),
    line: i32,
    column: i32,

    ~init() { _.file.deinit(); }
}

pub struct MsgData {
    text: std.array_list.Managed(u8),
    location: MsgLocation?,

    ~init() {
        _.text.deinit();
        if (*loc := _.location) loc.~init();
    }
}

pub struct Msg {
    kind: MsgKind,
    data: MsgData,
    notes: std.array_list.Managed(MsgData),

    ~init() {
        _.data.~init();
        for (*n of _.notes.items) n.~init();
        _.notes.deinit();
    }
}

pub struct DriverDiagnostic {
    code: u32,
    category: Category,
    text: std.array_list.Managed(u8),
    path: std.array_list.Managed(u8),
    line: u32,
    column: u32,
    end_line: u32,
    end_column: u32,
    has_undefined_range: bool,

    ~init() {
        _.text.deinit();
        _.path.deinit();
    }
}

pub struct Diagnostic {
    code: u32,
    severity: Severity,
    span: Span?,
    text: std.array_list.Managed(u8),
    related: std.array_list.Managed(Diagnostic),

    static fn init(
        allocator: std.mem.Allocator,
        code: u32,
        severity: Severity,
        span: Span?,
        text: []const u8,
    ): Diagnostic! {
        let buf = std.array_list.Managed(u8).init(allocator);
        buf.appendSlice(text)?;
        return Diagnostic{
            code: code,
            severity: severity,
            span: span,
            text: move buf,
            related: std.array_list.Managed(Diagnostic).init(allocator),
        };
    }

    ~init() {
        _.text.deinit();
        for (*r of _.related.items) r.~init();
        _.related.deinit();
    }
}

pub struct EntryKey {
    is_closing_note: bool,
    file: std.array_list.Managed(u8),
    line: i64,
    column: i64,
    code: u32,
    text: std.array_list.Managed(u8),

    ~init() {
        _.file.deinit();
        _.text.deinit();
    }

    fn order(other: EntryKey): std.math.Order {
        if (_.is_closing_note != other.is_closing_note) {
            return if (!_.is_closing_note) .lt else .gt;
        }
        const f = std.mem.order(u8, _.file.items, other.file.items);
        if (f != .eq) return f;
        const l = std.math.order(_.line, other.line);
        if (l != .eq) return l;
        const c = std.math.order(_.column, other.column);
        if (c != .eq) return c;
        const k = std.math.order(_.code, other.code);
        if (k != .eq) return k;
        return std.mem.order(u8, _.text.items, other.text.items);
    }

    fn eql(other: EntryKey): bool { return _.order(other) == .eq; }
}

pub struct Entry {
    key: EntryKey,
    message: Msg,

    static fn init(allocator: std.mem.Allocator, code: u32, move message: Msg): Entry! {
        let file = std.array_list.Managed(u8).init(allocator);
        let line: i64 = 0;
        let column: i64 = 0;
        let has_loc = false;
        if (loc := message.data.location) {
            file.appendSlice(loc.file.items)?;
            line = @as(i64, loc.line);
            column = @as(i64, loc.column);
            has_loc = true;
        }
        const is_closing_note = message.kind == .Note && !has_loc;
        let text = std.array_list.Managed(u8).init(allocator);
        text.appendSlice(message.data.text.items)?;
        return Entry{
            key: EntryKey{
                is_closing_note: is_closing_note,
                file: move file,
                line: line,
                column: column,
                code: code,
                text: move text,
            },
            message: move message,
        };
    }

    ~init() {
        _.key.~init();
        _.message.~init();
    }
}

pub struct Log {
    errors: usize,
    warnings: usize,
    msgs: std.array_list.Managed(Msg),

    static fn init(allocator: std.mem.Allocator): Log {
        return Log{ errors: 0, warnings: 0, msgs: std.array_list.Managed(Msg).init(allocator) };
    }

    ~init() {
        for (*m of _.msgs.items) m.~init();
        _.msgs.deinit();
    }

    fn addMsg(*_, move message: Msg)! { _.msgs.append(move message)?; }
}

pub struct DiagnosticBuffer {
    diagnostics: std.array_list.Managed(Diagnostic),

    static fn init(allocator: std.mem.Allocator): DiagnosticBuffer {
        return DiagnosticBuffer{ diagnostics: std.array_list.Managed(Diagnostic).init(allocator) };
    }

    ~init() {
        for (*d of _.diagnostics.items) d.~init();
        _.diagnostics.deinit();
    }

    fn takeErrorsFoundAtLoad(*_, allocator: std.mem.Allocator): (std.array_list.Managed(u8))?! {
        let best_idx: usize? = null;
        for (i of 0.._.diagnostics.items.len) {
            const d = _.diagnostics.items[i];
            if (!isFoundAtLoad(d.code, d.severity)) continue;
            if (bi := best_idx) {
                const cur_span = d.span;
                const best_span = _.diagnostics.items[bi].span;
                if (cur_span != null && (best_span == null || cur_span.?.order(best_span.?) == .lt)) {
                    best_idx = i;
                }
            } else {
                best_idx = i;
            }
        }
        const idx = best_idx ?? return null;
        let sentence = std.array_list.Managed(u8).init(allocator);
        sentence.appendSlice(_.diagnostics.items[idx].text.items)?;
        let write_idx: usize = 0;
        for (read_idx of 0.._.diagnostics.items.len) {
            if (isFoundAtLoad(_.diagnostics.items[read_idx].code, _.diagnostics.items[read_idx].severity)) {
                _.diagnostics.items[read_idx].~init();
                continue;
            }
            if (write_idx != read_idx) _.diagnostics.items[write_idx] = _.diagnostics.items[read_idx];
            write_idx += 1;
        }
        _.diagnostics.shrinkRetainingCapacity(write_idx);
        return move sentence;
    }
}

pub struct Diagnostics {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(Entry),
    internal_errors: std.array_list.Managed(InternalError),
    error_count: usize,
    has_run_to_end: bool,
    should_list_silenced: bool,

    static fn init(allocator: std.mem.Allocator): Diagnostics {
        return Diagnostics{
            allocator: allocator,
            entries: std.array_list.Managed(Entry).init(allocator),
            internal_errors: std.array_list.Managed(InternalError).init(allocator),
            error_count: 0,
            has_run_to_end: false,
            should_list_silenced: false,
        };
    }

    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        for (*ie of _.internal_errors.items) ie.~init();
        _.internal_errors.deinit();
    }

    fn hasErrors(): bool { return _.error_count > 0 || _.hasInternalErrors(); }
    fn hasInternalErrors(): bool { return _.internal_errors.items.len > 0; }

    fn addMessage(*_, code: u32, move message: Msg)! {
        if (message.kind == .Err) _.error_count += 1;
        _.entries.append(Entry.init(_.allocator, code, move message)?)?;
    }

    fn reportInternalError(*_, stage: u8, move message: std.array_list.Managed(u8))! {
        _.internal_errors.append(InternalError{ stage: stage, message: move message })?;
    }

    fn addInternalError(*_, move err_item: InternalError)! {
        _.internal_errors.append(move err_item)?;
    }

    fn dropInvalidPatternsBesideOtherErrors(*_, invalid_pattern_code: u32) {
        let has_invalid = false;
        for (e of _.entries.items) {
            if (e.key.code == invalid_pattern_code) { has_invalid = true; break; }
        }
        if (!has_invalid) return;
        let write_idx: usize = 0;
        for (read_idx of 0.._.entries.items.len) {
            const cur = _.entries.items[read_idx];
            let drop_it = false;
            if (cur.key.code == invalid_pattern_code) {
                for (other of _.entries.items) {
                    if (other.message.kind == .Err && other.key.code != invalid_pattern_code
                        && other.key.line == cur.key.line
                        && std.mem.eql(u8, other.key.file.items, cur.key.file.items))
                    {
                        drop_it = true;
                        break;
                    }
                }
            }
            if (drop_it) { _.entries.items[read_idx].~init(); continue; }
            if (write_idx != read_idx) _.entries.items[write_idx] = _.entries.items[read_idx];
            write_idx += 1;
        }
        _.entries.shrinkRetainingCapacity(write_idx);
    }

    fn writeTo(move _, log: *Log)! {
        let self_owned = move _;
        defer self_owned.~init();
        const empty_ctx: void = undefined;
        std.mem.sort(Entry, self_owned.entries.items, empty_ctx, entryLessThan);
        let write_idx: usize = 0;
        for (read_idx of 0..self_owned.entries.items.len) {
            if (write_idx > 0 && self_owned.entries.items[write_idx - 1].key.eql(self_owned.entries.items[read_idx].key)) {
                self_owned.entries.items[read_idx].~init();
                continue;
            }
            if (write_idx != read_idx) self_owned.entries.items[write_idx] = self_owned.entries.items[read_idx];
            write_idx += 1;
        }
        self_owned.entries.shrinkRetainingCapacity(write_idx);
        for (entry of self_owned.entries.items) {
            writeMessage(log, entry.message)?;
        }
        self_owned.entries.clearRetainingCapacity();
        writeInternalErrors(self_owned.allocator, log, self_owned.internal_errors.items)?;
    }
}

fn entryLessThan(ctx: void, lhs: Entry, rhs: Entry): bool {
    * = ctx;
    return lhs.key.order(rhs.key) == .lt;
}

fn internalErrorLessThan(ctx: void, lhs: InternalError, rhs: InternalError): bool {
    * = ctx;
    if (lhs.stage != rhs.stage) return lhs.stage < rhs.stage;
    return std.mem.order(u8, lhs.message.items, rhs.message.items) == .lt;
}

pub fn effectOf(origin: FileOrigin, category: Category): Effect {
    return switch (origin) {
        .Runtime => .InternalError,
        .EvaluatedText => if (category == .Error) .StopsBuild else .Dropped,
        else => if (category == .Error) .StopsBuild else .Warns,
    };
}

pub fn isFoundAtLoad(code: u32, severity: Severity): bool {
    if (severity != .Error) return false;
    return code >= 100_000 && code <= 100_050;
}

pub fn writeMessage(log: *Log, move message: Msg)! {
    switch (message.kind) {
        .Err => log.errors += 1,
        .Warn => log.warnings += 1,
        .Note, .Debug, .Verbose => {},
    }
    log.addMsg(move message)?;
}

fn stageName(stage: u8): []const u8 {
    return switch (stage) {
        0 => "load",
        1 => "check",
        2 => "lower",
        3 => "link",
        else => "aot",
    };
}

fn writeInternalErrors(allocator: std.mem.Allocator, log: *Log, errors: []InternalError)! {
    const empty_ctx: void = undefined;
    std.mem.sort(InternalError, errors, empty_ctx, internalErrorLessThan);
    let count: usize = 0;
    for (i of 0..errors.len) {
        if (i > 0 && errors[i].stage == errors[i - 1].stage
            && std.mem.eql(u8, errors[i].message.items, errors[i - 1].message.items)) continue;
        count += 1;
    }
    let emitted: usize = 0;
    for (i of 0..errors.len) {
        if (i > 0 && errors[i].stage == errors[i - 1].stage
            && std.mem.eql(u8, errors[i].message.items, errors[i - 1].message.items)) continue;
        let text = std.array_list.Managed(u8).init(allocator);
        text.appendSlice("internal compiler error (")?;
        text.appendSlice(stageName(errors[i].stage))?;
        text.appendSlice("): ")?;
        text.appendSlice(errors[i].message.items)?;
        let notes = std.array_list.Managed(MsgData).init(allocator);
        if (emitted + 1 == count) {
            notes.append(dataWithoutLocation(allocator, BUG_REPORT_REQUEST)?)?;
        }
        writeMessage(log, Msg{
            kind: .Err,
            data: MsgData{ text: move text, location: null },
            notes: move notes,
        })?;
        emitted += 1;
    }
}

pub fn dataWithoutLocation(allocator: std.mem.Allocator, text: []const u8): MsgData! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.appendSlice(text)?;
    return MsgData{ text: move buf, location: null };
}

pub fn appendLocation(message: *std.array_list.Managed(u8), path: []const u8, line: u32, column: u32)! {
    message.appendSlice(" at ")?;
    message.appendSlice(path)?;
    let num_buf: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&num_buf, ":{d}:{d}", .{ line, column }) catch "";
    message.appendSlice(formatted)?;
}

pub fn appendSourceText(message: *std.array_list.Managed(u8), source: []const u8, span: Span)! {
    const start = @as(usize, span.start);
    const end = @min(@as(usize, span.end), start + MAX_PRINTED_SOURCE_BYTES);
    if (start >= end || end > source.len) return;
    message.appendSlice(": ")?;
    message.appendSlice(source[start..end])?;
}

pub fn toLogMessage(allocator: std.mem.Allocator, reported: DriverDiagnostic, severity: Severity): Msg! {
    let text = std.array_list.Managed(u8).init(allocator);
    text.appendSlice(reported.text.items)?;
    let loc: MsgLocation? = null;
    if (!reported.has_undefined_range && reported.path.items.len > 0) {
        let p = std.array_list.Managed(u8).init(allocator);
        p.appendSlice(reported.path.items)?;
        loc = MsgLocation{
            file: move p,
            line: @as(i32, @intCast(reported.line)),
            column: @as(i32, @intCast(reported.column)),
        };
    }
    const kind: MsgKind = switch (severity) {
        .Error => .Err,
        .Warning => .Warn,
        .Note => .Note,
    };
    return Msg{
        kind: kind,
        data: MsgData{ text: move text, location: move loc },
        notes: std.array_list.Managed(MsgData).init(allocator),
    };
}
