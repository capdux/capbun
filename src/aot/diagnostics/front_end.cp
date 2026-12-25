// Source: bun-v1.5.0 src/aot/diagnostics/front_end.rs | Eco: decouple

import shared from "./shared.cp";
import sink from "./sink.cp";

pub const Severity = shared.Severity;
pub const Category = shared.Category;
pub const Diagnostics = sink.Diagnostics;
pub const Diagnostic = sink.Diagnostic;
pub const DriverDiagnostic = sink.DriverDiagnostic;
pub const Effect = sink.Effect;
pub const FileOrigin = sink.FileOrigin;
pub const Span = sink.Span;
pub const MsgKind = sink.MsgKind;

pub const DEEPEST_THAT_MUST_BE_WALKED: u32 = 2000;
pub const CANNOT_READ_FILE: u32 = 5083;
pub const MODULE_NOT_FOUND_TS: u32 = 2307;

pub enum DiagnosticCode: u32 {
    EntryPointNotFound = 100_001,
    EntryPointIsBuiltinModule = 100_002,
    EntryPointIsExternal = 100_003,
    DependencyHasTypeErrors = 100_004,
    ModuleNotFound = 100_005,
    PackageNotFound = 100_006,
    BuiltinModuleNotFound = 100_007,
    PackagePathNotExported = 100_008,
    PackageImportNotDefined = 100_009,
    InvalidModuleSpecifier = 100_010,
    InvalidPackageTarget = 100_011,
    InvalidPackageConfiguration = 100_012,
    UnsupportedDirectoryImport = 100_013,
    QueryStringInSpecifier = 100_014,
    DataFileIsRefused = 100_015,
    FileIsNotAProgram = 100_016,
    ExportNotFound = 100_017,
    AmbiguousExport = 100_018,
    FileNestedTooDeeply = 100_019,
    ProgramLimitExceeded = 100_020,
    ProgramTooLarge = 100_021,
    FeatureArgumentCount = 100_022,
    FeatureArgumentNotString = 100_023,
    FeatureFlagNotAscii = 100_024,
    FeatureOutsideCondition = 100_025,
    FeatureImportedTwice = 100_026,
    UnknownBundleExport = 100_027,
    ImportStatementInCommonJs = 100_028,
    MacroInExportStar = 100_029,
    MacroInExportFrom = 100_030,
    TryRequireInstead = 100_031,
    CommonJsBecauseModule = 100_032,
    CommonJsBecauseExports = 100_033,
    CommonJsBecauseReturn = 100_034,
    CommonJsBecauseWith = 100_035,

    fn number(): u32 { return @intFromEnum(_); }
}

pub enum EntryPointFailureKind: u8 { NotFound, BuiltinModule, External }

pub struct UnresolvedEntryPoint {
    index: usize,
    reason: EntryPointFailureKind,
}

pub struct BuildDiagnostic {
    diagnostic: DriverDiagnostic,
    effect: Effect,
}

pub enum CodeFailure: u8 {
    ModuleNotFound,
    PackageNotFound,
    BuiltinModuleNotFound,
    PackagePathNotExported,
    PackageImportNotDefined,
    InvalidModuleSpecifier,
    InvalidPackageTarget,
    InvalidPackageConfiguration,
    UnsupportedDirectoryImport,
    QueryString,
}

pub enum FailureEffect: u8 { StopsBuild, ThrowsAtSite }

pub enum IncompleteBecause: u8 { NestedTooDeeply, OutOfStack }

pub struct IncompleteFile {
    path: []const u8,
    because: IncompleteBecause,
    deepest_nesting: u32,
    line: u32?,
    column: u32?,
    message_text: []const u8,
}

pub struct LinkLimitError {
    purpose: []const u8,
    maximum: u64,
    count: u64,
}

pub enum FoldErrorKind: u8 {
    FeatureArgumentCount,
    FeatureArgumentNotString,
    FeatureFlagNotAscii,
    FeatureOutsideCondition,
    FeatureImportedTwice,
    UnknownBundleExport,
    ImportStatementInCommonJs,
    MacroInExportStar,
    MacroInExportFrom,
}

pub struct CommonJsEvidence {
    bits: u8,

    static const MODULE: u8 = 1 << 0;
    static const EXPORTS: u8 = 1 << 1;
    static const TOP_LEVEL_RETURN: u8 = 1 << 2;
    static const WITH_STATEMENT: u8 = 1 << 3;

    fn contains(bit: u8): bool { return (_.bits & bit) != 0; }
}

pub struct FoldError {
    kind: FoldErrorKind,
    span: Span,
    name_text: []const u8,
    quoted_specifier: []const u8,
    evidence: CommonJsEvidence,
}

pub enum ModuleRefKind: u8 { File, Inner, Facade, Check, Runtime, External }

pub struct ModuleRefInfo {
    kind: ModuleRefKind,
    display_path: []const u8,
    runtime_specifier: []const u8,
    external_specifier: []const u8,
}

pub struct SpecifierUse {
    is_dynamic: bool,
    spec_id: u32,
    pos: u32,
}

pub struct SyntaxErrorRecord {
    code: u32,
    start: u32,
    end: u32,
    text: []const u8,
}

pub fn addLoadFailure(
    diags: *Diagnostics,
    unresolved: []const UnresolvedEntryPoint,
    entry_points: []const []const u8,
    stage: u8,
    build_diags: []const BuildDiagnostic,
)! {
    for (item of unresolved) {
        const code: DiagnosticCode = switch (item.reason) {
            .NotFound => .EntryPointNotFound,
            .BuiltinModule => .EntryPointIsBuiltinModule,
            .External => .EntryPointIsExternal,
        };
        const ep = if (item.index < entry_points.len) entry_points[item.index] else "";
        const msg = makeSimpleMsg(diags.allocator, .Err, ep)?;
        diags.addMessage(code.number(), move msg)?;
    }
    addBuildDiagnostics(diags, stage, build_diags)?;
}

pub fn addBuildDiagnostics(
    diags: *Diagnostics,
    stage: u8,
    build_diags: []const BuildDiagnostic,
)! {
    for (bd of build_diags) {
        switch (bd.effect) {
            .StopsBuild => {
                const msg = sink.toLogMessage(diags.allocator, bd.diagnostic, .Error)?;
                diags.addMessage(bd.diagnostic.code, move msg)?;
            },
            .Warns => {
                const msg = sink.toLogMessage(diags.allocator, bd.diagnostic, .Warning)?;
                diags.addMessage(bd.diagnostic.code, move msg)?;
            },
            .WithdrawsTrust, .Dropped => continue,
            .InternalError => {
                let message = std.array_list.Managed(u8).init(diags.allocator);
                let num_buf: [24]u8 = undefined;
                const prefix = std.fmt.bufPrint(&num_buf, "TS{d}: ", .{ bd.diagnostic.code }) catch "TS: ";
                message.appendSlice(prefix)?;
                message.appendSlice(bd.diagnostic.text.items)?;
                if (bd.diagnostic.path.items.len > 0) {
                    sink.appendLocation(*message, bd.diagnostic.path.items, bd.diagnostic.line, bd.diagnostic.column)?;
                }
                diags.reportInternalError(stage, move message)?;
            },
        }
    }
}

pub fn addDependencyTypeErrors(
    diags: *Diagnostics,
    package_names: []const []const u8,
    file_paths: []const []const u8,
): usize! {
    const count = @min(package_names.len, file_paths.len);
    if (count == 0) return 0;

    let emitted_pkgs = std.array_list.Managed([]const u8).init(diags.allocator);
    defer emitted_pkgs.deinit();

    for (i of 0..count) {
        const pkg = package_names[i];
        let seen = false;
        for (p of emitted_pkgs.items) {
            if (std.mem.eql(u8, p, pkg)) { seen = true; break; }
        }
        if (seen) continue;
        emitted_pkgs.append(pkg)?;

        let pkg_errors: usize = 0;
        for (j of i..count) {
            if (std.mem.eql(u8, package_names[j], pkg)) pkg_errors += 1;
        }
        let text = std.array_list.Managed(u8).init(diags.allocator);
        text.appendSlice(pkg)?;
        text.appendSlice(": ")?;
        let num_buf: [32]u8 = undefined;
        const suffix = if (pkg_errors == 1) "1 type error" else (std.fmt.bufPrint(&num_buf, "{d} type errors", .{ pkg_errors }) catch "type errors");
        text.appendSlice(suffix)?;
        const msg = sink.Msg{
            kind: .Warn,
            data: sink.MsgData{ text: move text, location: null },
            notes: std.array_list.Managed(sink.MsgData).init(diags.allocator),
        };
        diags.addMessage(DiagnosticCode.DependencyHasTypeErrors.number(), move msg)?;
    }

    let unique_files: usize = 0;
    for (i of 0..count) {
        let dup = false;
        for (j of 0..i) {
            if (std.mem.eql(u8, file_paths[j], file_paths[i])) { dup = true; break; }
        }
        if (!dup) unique_files += 1;
    }
    return unique_files;
}

pub fn addUnreadableFile(diags: *Diagnostics, path: []const u8)! {
    let text = std.array_list.Managed(u8).init(diags.allocator);
    text.appendSlice("Cannot read file '")?;
    text.appendSlice(path)?;
    text.appendSlice("'.")?;
    const msg = sink.Msg{
        kind: .Err,
        data: sink.MsgData{ text: move text, location: null },
        notes: std.array_list.Managed(sink.MsgData).init(diags.allocator),
    };
    diags.addMessage(CANNOT_READ_FILE, move msg)?;
}

pub fn addSyntaxErrors(diags: *Diagnostics, file_path: []const u8, errors: []const SyntaxErrorRecord)! {
    for (e of errors) {
        let text = std.array_list.Managed(u8).init(diags.allocator);
        text.appendSlice(e.text)?;
        let path_owned = std.array_list.Managed(u8).init(diags.allocator);
        path_owned.appendSlice(file_path)?;
        let reported = DriverDiagnostic{
            code: e.code,
            category: .Error,
            text: move text,
            path: move path_owned,
            line: 0,
            column: 0,
            end_line: 0,
            end_column: 0,
            has_undefined_range: false,
        };
        defer reported.~init();
        const msg = sink.toLogMessage(diags.allocator, reported, .Error)?;
        diags.addMessage(e.code, move msg)?;
    }
}

pub fn addIncompleteFiles(diags: *Diagnostics, incomplete: []const IncompleteFile)! {
    for (file of incomplete) {
        if (file.because == .OutOfStack && file.deepest_nesting <= DEEPEST_THAT_MUST_BE_WALKED) {
            let msg = std.array_list.Managed(u8).init(diags.allocator);
            msg.appendSlice(file.message_text)?;
            diags.reportInternalError(1, move msg)?;
            continue;
        }
        let text = std.array_list.Managed(u8).init(diags.allocator);
        text.appendSlice("File nested too deeply: ")?;
        text.appendSlice(file.path)?;
        let path_owned = std.array_list.Managed(u8).init(diags.allocator);
        let has_undef = true;
        let ln: u32 = 0;
        let col: u32 = 0;
        if (file.because == .NestedTooDeeply) {
            if (l := file.line) {
                if (c := file.column) {
                    path_owned.appendSlice(file.path)?;
                    ln = l;
                    col = c;
                    has_undef = false;
                }
            }
        }
        let reported = DriverDiagnostic{
            code: DiagnosticCode.FileNestedTooDeeply.number(),
            category: .Error,
            text: move text,
            path: move path_owned,
            line: ln,
            column: col,
            end_line: ln,
            end_column: col,
            has_undefined_range: has_undef,
        };
        defer reported.~init();
        const msg = sink.toLogMessage(diags.allocator, reported, .Error)?;
        diags.addMessage(DiagnosticCode.FileNestedTooDeeply.number(), move msg)?;
    }
}

pub fn addLinkErrors(diags: *Diagnostics, errors: []const LinkLimitError)! {
    for (e of errors) {
        let text = std.array_list.Managed(u8).init(diags.allocator);
        let buf: [128]u8 = undefined;
        const formatted = std.fmt.bufPrint(&buf, "Program limit exceeded for {s}: max {d}, got {d}", .{ e.purpose, e.maximum, e.count }) catch "Program limit exceeded";
        text.appendSlice(formatted)?;
        const msg = sink.Msg{
            kind: .Err,
            data: sink.MsgData{ text: move text, location: null },
            notes: std.array_list.Managed(sink.MsgData).init(diags.allocator),
        };
        diags.addMessage(DiagnosticCode.ProgramLimitExceeded.number(), move msg)?;
    }
}

pub fn addEmitError(diags: *Diagnostics, bytes: u64)! {
    let text = std.array_list.Managed(u8).init(diags.allocator);
    let buf: [64]u8 = undefined;
    const formatted = std.fmt.bufPrint(&buf, "Program too large: {d} bytes", .{ bytes }) catch "Program too large";
    text.appendSlice(formatted)?;
    const msg = sink.Msg{
        kind: .Err,
        data: sink.MsgData{ text: move text, location: null },
        notes: std.array_list.Managed(sink.MsgData).init(diags.allocator),
    };
    diags.addMessage(DiagnosticCode.ProgramTooLarge.number(), move msg)?;
}

pub fn atSpecifier(statement: Span, uses: []const SpecifierUse, specifier: u32): Span {
    for (it of uses) {
        if (!it.is_dynamic && it.spec_id == specifier
            && it.pos >= statement.start && it.pos < statement.end)
        {
            return Span{ file: statement.file, start: it.pos, end: statement.end };
        }
    }
    return statement;
}

pub fn codeOfFailure(failure: CodeFailure): DiagnosticCode {
    return switch (failure) {
        .ModuleNotFound => .ModuleNotFound,
        .PackageNotFound => .PackageNotFound,
        .BuiltinModuleNotFound => .BuiltinModuleNotFound,
        .PackagePathNotExported => .PackagePathNotExported,
        .PackageImportNotDefined => .PackageImportNotDefined,
        .InvalidModuleSpecifier => .InvalidModuleSpecifier,
        .InvalidPackageTarget => .InvalidPackageTarget,
        .InvalidPackageConfiguration => .InvalidPackageConfiguration,
        .UnsupportedDirectoryImport => .UnsupportedDirectoryImport,
        .QueryString => .QueryStringInSpecifier,
    };
}

pub fn foldErrorDiagnostic(allocator: std.mem.Allocator, fold_err: FoldError): Diagnostic! {
    const code: DiagnosticCode = switch (fold_err.kind) {
        .FeatureArgumentCount => .FeatureArgumentCount,
        .FeatureArgumentNotString => .FeatureArgumentNotString,
        .FeatureFlagNotAscii => .FeatureFlagNotAscii,
        .FeatureOutsideCondition => .FeatureOutsideCondition,
        .FeatureImportedTwice => .FeatureImportedTwice,
        .UnknownBundleExport => .UnknownBundleExport,
        .ImportStatementInCommonJs => .ImportStatementInCommonJs,
        .MacroInExportStar => .MacroInExportStar,
        .MacroInExportFrom => .MacroInExportFrom,
    };
    let diag = Diagnostic.init(allocator, code.number(), .Error, fold_err.span, fold_err.name_text)?;
    if (fold_err.kind == .ImportStatementInCommonJs) {
        let notes = commonJsNotes(allocator, fold_err.span, fold_err.quoted_specifier, fold_err.evidence)?;
        for (n of notes.items) diag.related.append(n)?;
        notes.deinit();
    }
    return move diag;
}

pub fn commonJsNotes(
    allocator: std.mem.Allocator,
    span: Span?,
    quoted_specifier: []const u8,
    evidence: CommonJsEvidence,
): std.array_list.Managed(Diagnostic)! {
    let notes = std.array_list.Managed(Diagnostic).init(allocator);
    notes.append(Diagnostic.init(allocator, DiagnosticCode.TryRequireInstead.number(), .Note, span, quoted_specifier)?)?;
    if (evidence.contains(CommonJsEvidence.MODULE)) {
        notes.append(Diagnostic.init(allocator, DiagnosticCode.CommonJsBecauseModule.number(), .Note, span, "module")?)?;
    }
    if (evidence.contains(CommonJsEvidence.EXPORTS)) {
        notes.append(Diagnostic.init(allocator, DiagnosticCode.CommonJsBecauseExports.number(), .Note, span, "exports")?)?;
    }
    if (evidence.contains(CommonJsEvidence.TOP_LEVEL_RETURN)) {
        notes.append(Diagnostic.init(allocator, DiagnosticCode.CommonJsBecauseReturn.number(), .Note, span, "")?)?;
    }
    if (evidence.contains(CommonJsEvidence.WITH_STATEMENT)) {
        notes.append(Diagnostic.init(allocator, DiagnosticCode.CommonJsBecauseWith.number(), .Note, span, "")?)?;
    }
    return move notes;
}

pub fn moduleName(info: ModuleRefInfo): []const u8 {
    return switch (info.kind) {
        .File, .Inner, .Facade, .Check => info.display_path,
        .Runtime => info.runtime_specifier,
        .External => info.external_specifier,
    };
}

fn makeSimpleMsg(allocator: std.mem.Allocator, kind: MsgKind, text: []const u8): sink.Msg! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.appendSlice(text)?;
    return sink.Msg{
        kind: kind,
        data: sink.MsgData{ text: move buf, location: null },
        notes: std.array_list.Managed(sink.MsgData).init(allocator),
    };
}
