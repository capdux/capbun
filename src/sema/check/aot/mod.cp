// Source: bun-v1.5.0 src/sema/check/aot/mod.rs | Eco: standalone
//! Ahead-of-time type-checker module index, visibility catalog, and sibling re-exports.

import alias_mentions_mod from "./alias_mentions.cp";
import const_inlining_mod from "./const_inlining.cp";
import diagnostic_location_mod from "./diagnostic_location.cp";
import diagnostic_subject_mod from "./diagnostic_subject.cp";
import early_errors_mod from "./early_errors.cp";
import type_identity_mod from "./type_identity.cp";

pub const alias_mentions = alias_mentions_mod;
pub const const_inlining = const_inlining_mod;
pub const diagnostic_location = diagnostic_location_mod;
pub const diagnostic_subject = diagnostic_subject_mod;
pub const early_errors = early_errors_mod;
pub const type_identity = type_identity_mod;

pub const ConstLocalPrefixes = const_inlining_mod.ConstLocalPrefixes;
pub const EarlyErrorChecker = early_errors_mod.EarlyErrorChecker;

pub const COMPILER_DECLARATIONS_PATH: string = "compiler.d.ts";

pub enum FileRole: u8 {
    Source,
    Declaration,
    Json,
    External,
}

pub enum ModuleVisibility: u8 {
    Public,
    CheckOnly,
    Private,
}

/// All 36 submodules declared by `src/sema/check/aot/mod.rs`.
pub enum AotSubmodule: u8 {
    AliasMentions,
    Answers,
    BuiltinTypes,
    CallTarget,
    ClassShape,
    ClassStores,
    CompiledFile,
    ConstInlining,
    ConstructorEvidence,
    ConstructorFunctionParents,
    ConstructorFunctions,
    DeadCode,
    DeclaredSignatures,
    DiagnosticClass,
    DiagnosticEffect,
    DiagnosticLocation,
    DiagnosticSubject,
    EarlyErrors,
    EnumConstants,
    InferredFromUse,
    KeptAnswers,
    LeftOutBodies,
    LoweringHooks,
    MemberTypes,
    ObjectMembers,
    ProgramSymbols,
    PrototypeLinks,
    Queries,
    QueryWriter,
    SuperCalls,
    Trust,
    TypeArguments,
    TypeIdentity,
    TypeRelations,
    TypeShape,
    WrittenType,

    fn visibility(): ModuleVisibility {
        return switch (_) {
            .AliasMentions, .BuiltinTypes, .DiagnosticClass, .DiagnosticEffect,
            .DiagnosticSubject, .Queries, .QueryWriter, .Trust, .TypeIdentity,
            .TypeShape => .Public,
            .CompiledFile, .ConstructorFunctions, .EarlyErrors,
            .EnumConstants => .CheckOnly,
            else => .Private,
        };
    }
}
