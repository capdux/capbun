// Source: bun-v1.5.0 src/sema/driver/compile/disk.rs | Eco: standalone
//! `Disk` implementation of `CodeHost`: parses source files and synthesizes JSON data modules.

import hir_data from "../../hir_from_data.cp";

pub const HirFileKind = hir_data.HirFileKind;
pub const HirFileRef = hir_data.HirFileRef;
pub const DataValue = hir_data.DataValue;
pub const DataValueModule = hir_data.DataValueModule;
pub const DataModule = hir_data.DataModule;
pub const HostValueEntry = hir_data.HostValueEntry;
pub const DataModuleTree = hir_data.DataModuleTree;

const NULL_DATA_VALUE: DataValue = .Null;

/// Sentinel data module used when a JSON file is parsed without host-supplied data.
pub fn moduleWithoutData(): DataModule {
    return DataModule{
        Value: DataValueModule{
            default_value: &NULL_DATA_VALUE,
            exports_keys: false,
        },
    };
}

/// Script kind override for compilation parsing.
pub enum ScriptKind: u8 {
    Js,
    Jsx,
    Ts,
    Tsx,
    Json,
    Dts,
    Mjs,
    Cjs,
    Mts,
    Cts,
}

/// Module detection mode from compiler options.
pub enum ModuleDetection: u8 {
    Auto,
    Legacy,
    Force,
}

/// Subset of compiler options consumed by `Disk::parse_code_as`.
pub struct CodeParseOptions {
    experimental_decorators: bool = false,
    module_detection: ModuleDetection = .Auto,
}

/// Request parameters passed to `CodeHost::parse_code`.
pub struct CodeParseRequest {
    path: []const u8 = "",
    options: CodeParseOptions = CodeParseOptions{},
    jsdoc: bool = false,
}

/// Parser options constructed by `Disk::parse_code_as` for `parse_for_compile`.
pub struct CompileParseOptions {
    path: []const u8 = "",
    script_kind: ScriptKind? = null,
    experimental_decorators: bool = false,
    every_file_is_a_module: bool = false,
    jsdoc: bool = false,
    accepts_legacy_octal: bool = false,
    ignores_pure_comments: bool = false,
}

/// Result of parsing a source file into HIR plus optional host values.
pub struct ParsedCode {
    hir: HirFileRef = HirFileRef{},
    host_values: []const HostValueEntry = undefined,
    extra_data: *!? = null,
}

pub type OpaqueOpt = *!?;
pub type ScriptKindOpt = ScriptKind?;

pub const ParseRuntimeJsonFn = *const fn (*!?, []const u8) OpaqueOpt;
pub const ScriptKindFn = *const fn (*!?, []const u8) ScriptKindOpt;
pub const ParseForCompileFn = *const fn (*!?, *const CompileParseOptions!, []const u8, *!?) HirFileRef;
pub const ModuleFromDataFn = *const fn (*const DataModule!, *!?, *!?) DataModuleTree;

/// Standalone adapter implementing `Disk`'s `CodeHost` methods.
pub struct DiskCodeHost {
    host_ctx: *!? = null,
    script_kind_fn: ScriptKindFn,
    parse_for_compile_fn: ParseForCompileFn,
    module_from_data_fn: ModuleFromDataFn,
    parse_runtime_package_json_fn: ParseRuntimeJsonFn,
    parse_runtime_tsconfig_fn: ParseRuntimeJsonFn,

    /// Parses `text` with an explicit optional `script_kind`, lowering JSON files through `module_from_data`.
    fn parseCodeAs(
        script_kind: ScriptKind?,
        arena: *!?,
        request: CodeParseRequest,
        text: []const u8,
        atoms: *!?,
    ): ParsedCode {
        const options = CompileParseOptions{
            path: request.path,
            script_kind: script_kind,
            experimental_decorators: request.options.experimental_decorators,
            every_file_is_a_module: request.options.module_detection == .Force,
            jsdoc: request.jsdoc,
            accepts_legacy_octal: false,
            ignores_pure_comments: false,
        };
        const file = _.parse_for_compile_fn(arena, &options, text, atoms);
        let tree = DataModuleTree.fromFile(file);
        if (file.kind == .Json) {
            const empty_mod = moduleWithoutData();
            tree = _.module_from_data_fn(&empty_mod, atoms, arena);
        }
        return ParsedCode{
            hir: tree.file,
            host_values: tree.host_values,
            extra_data: null,
        };
    }

    /// Parses a runtime `package.json` file.
    fn parseRuntimePackageJson(arena: *!?, text: []const u8): *!? {
        return _.parse_runtime_package_json_fn(arena, text);
    }

    /// Parses a runtime `tsconfig.json` file.
    fn parseRuntimeTsconfig(arena: *!?, text: []const u8): *!? {
        return _.parse_runtime_tsconfig_fn(arena, text);
    }

    /// Parses `text` by inferring `script_kind` from `request.path`.
    fn parseCode(
        arena: *!?,
        request: CodeParseRequest,
        text: []const u8,
        atoms: *!?,
    ): ParsedCode {
        const kind = _.script_kind_fn(_.host_ctx, request.path);
        return _.parseCodeAs(kind, arena, request, text, atoms);
    }
}
