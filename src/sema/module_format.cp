// Source: bun-v1.5.0 src/sema/module_format.rs | Eco: standalone
//! Module format types, CommonJS evidence bitflags, declared-type matrix, and submodule re-exports.

import esm_syntax_mod from "./module_format/esm_syntax.cp";
import main_module_mod from "./module_format/main_module.cp";

pub const ModuleFormat = esm_syntax_mod.ModuleFormat;
pub const EsmSyntax = esm_syntax_mod.EsmSyntax;
pub const HirFileView = esm_syntax_mod.HirFileView;
pub const statementEsmSyntax = esm_syntax_mod.statementEsmSyntax;
pub const fileEsmSyntax = esm_syntax_mod.fileEsmSyntax;

pub const HirMainModuleView = main_module_mod.HirMainModuleView;
pub const BoundMainModuleView = main_module_mod.BoundMainModuleView;
pub const findMainModuleComparison = main_module_mod.findMainModuleComparison;
pub const mainModuleOperand = main_module_mod.mainModuleOperand;
pub const settledMainModuleOperand = main_module_mod.settledMainModuleOperand;

pub enum DeclaredModuleType: u8 {
    Unknown,
    CommonJs,
    Esm,
}

/// Bitflag constants for `CommonJsEvidence`.
pub const CJS_EVIDENCE_MODULE: u8 = 1;
pub const CJS_EVIDENCE_EXPORTS: u8 = 2;
pub const CJS_EVIDENCE_WITH_STATEMENT: u8 = 4;
pub const CJS_EVIDENCE_TOP_LEVEL_RETURN: u8 = 8;
pub const CJS_EVIDENCE_ALL: u8 = 1 | 2 | 4 | 8;

/// Bitflags tracking CommonJS evidence observed in a file.
pub struct CommonJsEvidence {
    bits: u8 = 0,

    static fn empty(): CommonJsEvidence {
        return CommonJsEvidence{ bits: 0 };
    }

    static fn fromBitsTruncate(raw: u8): CommonJsEvidence {
        return CommonJsEvidence{ bits: raw & CJS_EVIDENCE_ALL };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: CommonJsEvidence): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: CommonJsEvidence): bool {
        return (_.bits & other.bits) != 0;
    }

    fn insert(*_, other: CommonJsEvidence) {
        _.bits |= other.bits & CJS_EVIDENCE_ALL;
    }

    fn remove(*_, other: CommonJsEvidence) {
        _.bits &= ~other.bits;
    }

    fn unionWith(other: CommonJsEvidence): CommonJsEvidence {
        return CommonJsEvidence{ bits: (_.bits | other.bits) & CJS_EVIDENCE_ALL };
    }

    fn intersectWith(other: CommonJsEvidence): CommonJsEvidence {
        return CommonJsEvidence{ bits: _.bits & other.bits };
    }

    fn eql(other: CommonJsEvidence): bool {
        return _.bits == other.bits;
    }
}

/// Resolved `ModuleFormat` for each possible package `DeclaredModuleType`.
pub struct FormatByDeclaredType {
    unknown: ModuleFormat = .Esm,
    commonjs: ModuleFormat = .Esm,
    esm: ModuleFormat = .Esm,

    static fn decidedByText(format: ModuleFormat): FormatByDeclaredType {
        return FormatByDeclaredType{
            unknown: format,
            commonjs: format,
            esm: format,
        };
    }

    fn isDecidedByText(): bool {
        return _.unknown == _.commonjs && _.commonjs == _.esm;
    }

    fn get(declared: DeclaredModuleType): ModuleFormat {
        return switch (declared) {
            .Unknown => _.unknown,
            .CommonJs => _.commonjs,
            .Esm => _.esm,
        };
    }

    fn eql(other: FormatByDeclaredType): bool {
        return _.unknown == other.unknown && _.commonjs == other.commonjs && _.esm == other.esm;
    }
}

/// Standalone error payload placeholder mirroring `crate::fold::FoldError`.
pub struct FoldErrorInfo {
    code: u32 = 0,
    start: u32 = 0,
    end: u32 = 0,
}

/// Result of deciding module formats across declared module types.
pub struct FormatDecision {
    formats: FormatByDeclaredType = FormatByDeclaredType{},
    fold_error: FoldErrorInfo? = null,
}
