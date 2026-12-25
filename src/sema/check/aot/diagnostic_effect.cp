// Source: bun-v1.5.0 src/sema/check/aot/diagnostic_effect.rs | Eco: standalone

pub enum DiagnosticClass: u8 {
    EarlyError = 0,
    TypeScriptGrammar = 1,
    Semantic = 2,
    MissingDeclaration = 3,
    Style = 4,
    DeclarationFile = 5,
    EmittedOutput = 6,

    const COUNT: usize = 7;
    const ALL: [7]DiagnosticClass = [
        .EarlyError,
        .TypeScriptGrammar,
        .Semantic,
        .MissingDeclaration,
        .Style,
        .DeclarationFile,
        .EmittedOutput,
    ];
}

pub enum Category: u8 {
    Error = 0,
    Warning = 1,
    Suggestion = 2,
    Message = 3,
}

pub enum FileOrigin: u8 {
    NoFile = 0,
    ProgramSource = 1,
    TestedSource = 2,
    ProgramJavaScript = 3,
    DependencySource = 4,
    DependencyJavaScript = 5,
    Declarations = 6,
    Runtime = 7,
    EvaluatedText = 8,

    const COUNT: usize = 9;
    const ALL: [9]FileOrigin = [
        .NoFile,
        .ProgramSource,
        .TestedSource,
        .ProgramJavaScript,
        .DependencySource,
        .DependencyJavaScript,
        .Declarations,
        .Runtime,
        .EvaluatedText,
    ];
}

pub enum Effect: u8 {
    StopsBuild = 0,
    Warns = 1,
    WithdrawsTrust = 2,
    Dropped = 3,
    InternalError = 4,
}

fn effect_of_error(origin: FileOrigin, cls: DiagnosticClass): Effect {
    switch (cls) {
        .DeclarationFile, .EmittedOutput => return .Dropped,
        .Style => {
            switch (origin) {
                .NoFile, .ProgramSource => return .StopsBuild,
                .TestedSource => return .Warns,
                .ProgramJavaScript,
                .DependencySource,
                .DependencyJavaScript,
                .Declarations,
                .Runtime,
                .EvaluatedText => return .Dropped,
            }
        },
        .EarlyError => {
            switch (origin) {
                .Runtime => return .InternalError,
                .EvaluatedText => return .WithdrawsTrust,
                .NoFile,
                .ProgramSource,
                .TestedSource,
                .ProgramJavaScript,
                .DependencySource,
                .DependencyJavaScript,
                .Declarations => return .StopsBuild,
            }
        },
        .Semantic => {
            switch (origin) {
                .NoFile, .ProgramSource => return .StopsBuild,
                .TestedSource => return .Warns,
                .DependencySource, .Runtime => return .WithdrawsTrust,
                .ProgramJavaScript,
                .DependencyJavaScript,
                .Declarations,
                .EvaluatedText => return .Dropped,
            }
        },
        .TypeScriptGrammar, .MissingDeclaration => {
            switch (origin) {
                .NoFile, .ProgramSource => return .StopsBuild,
                .TestedSource => return .Warns,
                .ProgramJavaScript,
                .DependencySource,
                .DependencyJavaScript,
                .Declarations,
                .Runtime,
                .EvaluatedText => return .Dropped,
            }
        },
    }
}

pub fn effect_of(origin: FileOrigin, cls: DiagnosticClass, category: Category): Effect {
    switch (category) {
        .Suggestion, .Message => {
            if (cls == .EarlyError) return effect_of_error(origin, cls);
            return .Dropped;
        },
        .Error => return effect_of_error(origin, cls),
        .Warning => {
            switch (effect_of_error(origin, cls)) {
                .StopsBuild, .Warns => return .Warns,
                .WithdrawsTrust, .Dropped, .InternalError => return .Dropped,
            }
        },
    }
}

pub struct ExpectedRow {
    cls: DiagnosticClass,
    by_origin: [9]Effect,
}

const S: Effect = .StopsBuild;
const W: Effect = .Warns;
const T: Effect = .WithdrawsTrust;
const D: Effect = .Dropped;
const I: Effect = .InternalError;

pub const EXPECTED_FOR_ERRORS: [7]ExpectedRow = [
    ExpectedRow{ cls: .EarlyError, by_origin: [S, S, S, S, S, S, S, I, T] },
    ExpectedRow{ cls: .TypeScriptGrammar, by_origin: [S, S, W, D, D, D, D, D, D] },
    ExpectedRow{ cls: .Semantic, by_origin: [S, S, W, D, T, D, D, T, D] },
    ExpectedRow{ cls: .MissingDeclaration, by_origin: [S, S, W, D, D, D, D, D, D] },
    ExpectedRow{ cls: .Style, by_origin: [S, S, W, D, D, D, D, D, D] },
    ExpectedRow{ cls: .DeclarationFile, by_origin: [D, D, D, D, D, D, D, D, D] },
    ExpectedRow{ cls: .EmittedOutput, by_origin: [D, D, D, D, D, D, D, D, D] },
];

pub fn verify_effect_table(): bool {
    let r: usize = 0;
    while (r < EXPECTED_FOR_ERRORS.len) : (r += 1) {
        const row = EXPECTED_FOR_ERRORS[r];
        if (row.cls != DiagnosticClass.ALL[r]) return false;
        let c: usize = 0;
        while (c < FileOrigin.COUNT) : (c += 1) {
            const origin = FileOrigin.ALL[c];
            const for_error = row.by_origin[c];
            if (effect_of(origin, row.cls, .Error) != for_error) return false;
            let for_warning: Effect = .Dropped;
            if (for_error == .StopsBuild || for_error == .Warns) for_warning = .Warns;
            let for_note: Effect = .Dropped;
            if (row.cls == .EarlyError) for_note = for_error;
            if (effect_of(origin, row.cls, .Warning) != for_warning) return false;
            if (effect_of(origin, row.cls, .Suggestion) != for_note) return false;
            if (effect_of(origin, row.cls, .Message) != for_note) return false;
        }
    }
    return true;
}

pub fn verify_origins_order(): bool {
    let i: usize = 0;
    while (i < FileOrigin.COUNT) : (i += 1) {
        if (@intFromEnum(FileOrigin.ALL[i]) != i) return false;
    }
    return true;
}
