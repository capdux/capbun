// Source: bun-v1.5.0 src/aot/diagnostics/engine_records.rs | Eco: decouple

import engine_records from "../engine/records.cp";
import int32_flows from "./int32_flows.cp";
import shared from "./shared.cp";
import sink from "./sink.cp";

pub const Position = engine_records.Position;
pub const ModuleId = engine_records.ModuleId;
pub const SourceLocation = engine_records.SourceLocation;
pub const UserDiagnosticRecord = int32_flows.UserDiagnosticRecord;
pub const UserDiagnosticKind = int32_flows.UserDiagnosticKind;
pub const Int32Flow = int32_flows.Int32Flow;
pub const Severity = shared.Severity;
pub const FileOrigin = sink.FileOrigin;
pub const Effect = sink.Effect;
pub const Diagnostics = sink.Diagnostics;

pub enum DiagnosticSeverity: u8 {
    Error,
    Warning,
    Note,
}

pub enum ModuleOrigin: u8 {
    Program,
    Dependency,
    Runtime,
}

pub struct InternalErrorRecord {
    kind_name: []const u8,
    kind_message: []const u8,
    stage: u8,
    location: SourceLocation,
    message_offset: u32,
    message_length: u32,
}

pub struct Witness {
    location: SourceLocation,
    function_id: u32?,
}

pub struct SourceEntry {
    path: []const u8,
    package_name: ([]const u8)?,
    origin: ModuleOrigin,
}

pub struct SourceTexts {
    entries: []const SourceEntry,

    fn path(module: ModuleId): []const u8 {
        const idx = module.index();
        if (idx >= _.entries.len) return "";
        return _.entries[idx].path;
    }

    fn packageName(module: ModuleId): ([]const u8)? {
        const idx = module.index();
        if (idx >= _.entries.len) return null;
        return _.entries[idx].package_name;
    }

    fn origin(module: ModuleId): ModuleOrigin {
        const idx = module.index();
        if (idx >= _.entries.len) return .Program;
        return _.entries[idx].origin;
    }
}

pub struct LocatedPosition {
    path: []const u8,
    line: u32,
    column: u32,
}

pub fn isAboutLoadByUnknownName(record: UserDiagnosticRecord): bool {
    return switch (record.kind) {
        .NonConstantImportPath, .NonConstantModuleName, .RequirePassedToUnseenCode => true,
        else => false,
    };
}

/// The package of a diagnostic that only says that code in a package is slower than it could be.
pub fn packageWithSlowCode(record: UserDiagnosticRecord, texts: SourceTexts): ([]const u8)? {
    if (record.kind != .RegExpPatternNotConstant) return null;
    const pos = engine_records.positionOf(record.location) ?? return null;
    return texts.packageName(pos.module);
}

pub fn addEngineRecords(
    diags: *Diagnostics,
    user_records: []const UserDiagnosticRecord,
    internal_records: []const InternalErrorRecord,
    text_pool: []const u8,
    texts: SourceTexts,
    runs_tests: bool,
    lists_slow_code_in_packages: bool,
)! {
    for (record of user_records) {
        if (runs_tests && isAboutLoadByUnknownName(record)) continue;
        if (!lists_slow_code_in_packages && packageWithSlowCode(record, texts) != null) continue;
        const msg_slice = sliceText(text_pool, record.message_offset, record.message_length);
        addUserDiagnostic(diags, record, msg_slice, texts, null)?;
    }
    for (record of internal_records) {
        const msg_slice = sliceText(text_pool, record.message_offset, record.message_length);
        addInternalErrorRecord(diags, record, msg_slice, null)?;
    }
}

pub fn addInternalErrorRecord(
    diags: *Diagnostics,
    record: InternalErrorRecord,
    text: []const u8,
    located: LocatedPosition?,
)! {
    const message = internalErrorText(diags.allocator, record, text, located)?;
    diags.reportInternalError(record.stage, move message)?;
}

pub fn addUserDiagnostic(
    diags: *Diagnostics,
    record: UserDiagnosticRecord,
    text: []const u8,
    texts: SourceTexts,
    flow: Int32Flow?,
)! {
    const sev = severityOf(kindSeverity(record.kind));
    let pos = engine_records.positionOf(record.location);
    let written = int32_flows.writeInt32Message(diags.allocator, record, flow)?;
    defer if (*w := written) w.~init();

    const final_text: []const u8 = if (w := written)
        w.message.items
    else
        textOrTemplate(text, kindTemplate(record.kind));

    if (w := written) {
        if (off := w.shown_offset) {
            if (p := pos) {
                pos = Position{ module: p.module, offset: off };
            }
        }
    }

    const origin = originOf(pos, texts);
    const eff = sink.effectOf(origin, sev.category());
    switch (eff) {
        .Dropped => { return; },
        .InternalError => {
            let msg = std.array_list.Managed(u8).init(diags.allocator);
            msg.appendSlice(final_text)?;
            if (p := pos) appendModulePath(*msg, texts, p.module)?;
            diags.reportInternalError(kindStage(record.kind), move msg)?;
            return;
        },
        .StopsBuild, .Warns, .WithdrawsTrust => {},
    }

    let text_owned = std.array_list.Managed(u8).init(diags.allocator);
    text_owned.appendSlice(final_text)?;
    let path_owned = std.array_list.Managed(u8).init(diags.allocator);
    if (p := pos) path_owned.appendSlice(texts.path(p.module))?;
    let reported = sink.DriverDiagnostic{
        code: kindCode(record.kind),
        category: sev.category(),
        text: move text_owned,
        path: move path_owned,
        line: 0,
        column: 0,
        end_line: 0,
        end_column: 0,
        has_undefined_range: pos == null,
    };
    defer reported.~init();
    const log_msg = sink.toLogMessage(diags.allocator, reported, sev)?;
    diags.addMessage(kindCode(record.kind), move log_msg)?;
}

pub fn internalErrorText(
    allocator: std.mem.Allocator,
    record: InternalErrorRecord,
    text: []const u8,
    located: LocatedPosition?,
): std.array_list.Managed(u8)! {
    let message = std.array_list.Managed(u8).init(allocator);
    message.appendSlice(record.kind_name)?;
    message.appendSlice(": ")?;
    message.appendSlice(textOrTemplate(text, record.kind_message))?;
    if (pos := located) {
        sink.appendLocation(*message, pos.path, pos.line, pos.column)?;
    }
    return move message;
}

fn appendModulePath(text: *std.array_list.Managed(u8), texts: SourceTexts, module: ModuleId)! {
    const p = texts.path(module);
    if (p.len > 0) {
        text.appendSlice(" at ")?;
        text.appendSlice(p)?;
    }
}

fn sliceText(pool: []const u8, offset: u32, length: u32): []const u8 {
    const start = @as(usize, offset);
    const end = @min(start + @as(usize, length), pool.len);
    if (start >= end) return "";
    return pool[start..end];
}

pub fn textOrTemplate(text: []const u8, template: []const u8): []const u8 {
    return if (text.len == 0) template else text;
}

pub fn originOf(position: Position?, texts: SourceTexts): FileOrigin {
    const pos = position ?? return .NoFile;
    return switch (texts.origin(pos.module)) {
        .Runtime => .Runtime,
        .Program, .Dependency => .NoFile,
    };
}

pub fn severityOf(severity: DiagnosticSeverity): Severity {
    return switch (severity) {
        .Error => .Error,
        .Warning => .Warning,
        .Note => .Note,
    };
}

fn kindSeverity(kind: UserDiagnosticKind): DiagnosticSeverity {
    return switch (kind) {
        .UnprovenInt32, .ConstantNotInt32, .InvalidRegExpLiteral => .Error,
        else => .Warning,
    };
}

fn kindCode(kind: UserDiagnosticKind): u32 {
    return 100_000 + @as(u32, @intFromEnum(kind));
}

fn kindStage(kind: UserDiagnosticKind): u8 {
    * = kind;
    return 3;
}

fn kindTemplate(kind: UserDiagnosticKind): []const u8 {
    return switch (kind) {
        .UnprovenInt32 => "value might not be an int32",
        .ConstantNotInt32 => "value is not an int32",
        .RegExpPatternNotConstant => "RegExp pattern is not constant",
        else => "compiler diagnostic",
    };
}
