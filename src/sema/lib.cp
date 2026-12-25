// Source: bun-v1.5.0 src/sema/lib.rs | Eco: standalone
//! A TypeScript type checker: resolves types on demand and reports TypeScript's errors by code and position.
//!
//! Large parts of `check` and `bind` are ported from typescript-go's checker and binder
//! (https://github.com/microsoft/typescript-go, Copyright Microsoft Corporation, Apache License 2.0).

/// Top-level modules exported by the `sema` TypeScript type checker crate.
pub enum SemaModule: u8 {
    Atom,
    Bind,
    Check,
    Components,
    Config,
    ConfigOptions,
    ContentMapper,
    Ecmascript,
    Erasure,
    FileAnalysis,
    Fold,
    Hir,
    HirFromData,
    ImportSites,
    Json,
    Local,
    Messages,
    ModuleFormat,
    Node,
    Program,
    Resolve,
    Session,
    Table,
    Types,
    Util,
    Verify,
}

pub const SEMA_MODULE_COUNT: usize = 26;
