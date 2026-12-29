// Source: bun-v1.5.0 src/aot/interface/generated.rs | Eco: standalone

pub const CODEGEN_SCHEMA_FILE: string = "aot_schema_interface.rs";

pub enum Architecture: u8 { X86_64 = 0, ARM64 = 1 }
pub enum Stage: u8 {
    Any = 0,
    Load = 1,
    BindModules = 2,
    Check = 3,
    Lower = 4,
    LinkAndEmit = 5,
    ReadAndVerify = 6,
    AnalyzeFlow = 7,
    Optimize = 8,
    PlanSlots = 9,
    Select = 10,
    NumberAndEncode = 11,
    ChooseRepresentations = 12,
    GenerateCode = 13,
    BuildImage = 14,
    RunTime = 15,
}
pub enum StatisticId: u16 { Modules = 0, Functions = 1, Instructions = 2 }
pub enum LimitId: u8 {
    MaxConstructorParentsFollowed = 0, MaxFunctionsGivenThis = 1,
    MaxTermsReadForProduct = 2, MaxDeclaredSignatureDepth = 3,
    const COUNT: usize = 4;
    const ALL: [4]LimitId = [ .MaxConstructorParentsFollowed, .MaxFunctionsGivenThis, .MaxTermsReadForProduct, .MaxDeclaredSignatureDepth ];
    fn value(arch: Architecture): u64 { * = arch; return switch (_) { .MaxConstructorParentsFollowed => 32, .MaxFunctionsGivenThis => 64, .MaxTermsReadForProduct => 128, .MaxDeclaredSignatureDepth => 32 }; }
}
