// Shared types across AOT frontend stages (load, bind, lower, link).

pub const FileId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const CallId = u32;
pub const SymbolId = u32;
pub const Atom = u32;
pub const VarDeclId = u32;
pub const BuiltinId = u16;
pub const ModuleId = u32;
pub const StringId = u32;

pub const NO_FILE: FileId = std.math.maxInt(u32);
pub const NO_SYMBOL: SymbolId = std.math.maxInt(u32);

pub const EXPLAIN_TEXT: u8 = 1 << 0;
pub const EXPLAIN_JSON: u8 = 1 << 1;

pub enum Stage {
    Load,
    BindModules,
    Check,
    Lower,
    LinkAndEmit,
}

pub enum ProjectId {
    Application,
    Runtime,
}

pub enum Platform {
    Linux,
    MacOs,
    Windows,
}

pub enum Shape {
    EsModule,
    Names,
    Value,
    AsToday,
}

pub enum CommonJsVariable {
    Dirname,
    Filename,
    Module,
    Exports,
    Require,
}

pub enum CodeLoadedAtRunTime {
    None,
    Announced,
    ByUnknownNamesAlone,
}

pub enum DependencyTypeErrors {
    NotChecked,
    Listed,
    Counted,
}

pub enum ModuleKind {
    EsModule,
    CommonJs,
    SourceText,
    Data,
    Code,
    Other,
}

pub struct ProgramFile {
    project: ProjectId,
    file: FileId,
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct FileExprPair {
    file: FileId,
    expr: ExprId,
}

pub struct ModulePaths {
    display_path: []const u8,
    public_path: []const u8,
    diagnostic_path: []const u8,
}

pub struct AtomTable {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 {
        if (atom < _.entries.len) return _.entries[atom];
        return "";
    }
}

pub struct StepClock {
    stage: Stage,
    steps_recorded: u32,
    static fn init(stage: Stage): StepClock {
        return StepClock{ stage: stage, steps_recorded: 0 };
    }
    fn end(*_, label: []const u8) {
        * = label;
        _.steps_recorded += 1;
    }
}

pub struct DiagnosticArg {
    bytes: std.array_list.Managed(u8),
    static fn from_slice(allocator: std.mem.Allocator, text: []const u8): DiagnosticArg! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(text)?;
        return DiagnosticArg{ bytes: out };
    }
    ~init() {
        _.bytes.deinit();
    }
}
