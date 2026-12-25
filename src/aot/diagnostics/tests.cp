// Source: bun-v1.5.0 src/aot/diagnostics/tests.rs | Eco: decouple

pub enum MsgKind: u8 { Error, Warn, Note }
pub enum DiagnosticClass: u8 { Semantic, Build, Resolve }
pub struct MsgLocation { file: []const u8, line: u32, column: u32 }
pub struct DiagMsg { kind: MsgKind, code: u32, text: []const u8, location: MsgLocation? }
pub struct KindText { kind: MsgKind, text: []const u8 }
pub struct KindCode { kind: MsgKind, code: u32 }

pub struct DriverDiagnostic {
    path: []const u8,
    has_undefined_range: bool,
    line: u32,
    column: u32,
    class_kind: DiagnosticClass,
    code: u32,
    message: []const u8,
}

pub struct BuildDiagnostic {
    diagnostic: DriverDiagnostic,
    effect: u8,
}

pub fn textOf(bytes: []const u8): []const u8 {
    return bytes;
}

pub fn codeOf(msg: DiagMsg): u32 {
    return msg.code;
}

pub fn kindsAndTexts(msgs: []const DiagMsg, allocator: std.mem.Allocator): std.array_list.Managed(KindText)! {
    let out = std.array_list.Managed(KindText).init(allocator);
    errdefer out.deinit();
    for (msg of msgs) {
        out.append(KindText{ kind: msg.kind, text: textOf(msg.text) })?;
    }
    return out;
}

pub fn kindsAndCodes(msgs: []const DiagMsg, allocator: std.mem.Allocator): std.array_list.Managed(KindCode)! {
    let out = std.array_list.Managed(KindCode).init(allocator);
    errdefer out.deinit();
    for (msg of msgs) {
        out.append(KindCode{ kind: msg.kind, code: codeOf(msg) })?;
    }
    return out;
}

pub fn describe(msgs: []const DiagMsg, allocator: std.mem.Allocator): std.array_list.Managed([]u8)! {
    let out = std.array_list.Managed([]u8).init(allocator);
    errdefer out.deinit();
    for (msg of msgs) {
        if (loc := msg.location) {
            const line = std.fmt.allocPrint(allocator, "{s}:{d}:{d} {s}", .{ loc.file, loc.line, loc.column, msg.text })?;
            out.append(line)?;
        } else {
            const line = std.fmt.allocPrint(allocator, "{s}", .{ msg.text })?;
            out.append(line)?;
        }
    }
    return out;
}

pub fn checkerError(path: []const u8, line: u32, column: u32, code: u32, message: []const u8): DriverDiagnostic {
    return DriverDiagnostic{
        path: path,
        has_undefined_range: path.len == 0,
        line: line,
        column: column,
        class_kind: .Semantic,
        code: code,
        message: message,
    };
}

pub fn withEffect(diagnostic: DriverDiagnostic, effect: u8): BuildDiagnostic {
    return BuildDiagnostic{ diagnostic: diagnostic, effect: effect };
}

pub fn fileNamed(paths: []const []const u8, target: []const u8): u32! {
    for (i of 0..paths.len) {
        if (std.mem.eql(u8, paths[i], target)) {
            return @as(u32, @intCast(i));
        }
    }
    return error.FileNotInProgram;
}
