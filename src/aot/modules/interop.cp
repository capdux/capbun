// Source: bun-v1.5.0 src/aot/modules/interop.rs | Eco: decouple

import builtins_table from "../builtins/table.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";

pub const ImportPhase = ir_gen.ImportPhase;
pub const ModuleKind = ir_gen.ModuleKind;
pub const RequireResult = ir_gen.RequireResult;
pub const SyntheticExportRule = ir_gen.SyntheticExportRule;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const Sources = load_sources.Sources;

pub enum FileRole: u8 { TypesOnly = 0, Checked = 1, Inferred = 2 }
pub enum ExternalKind: u8 { UncompiledCode = 0, HostValue = 1 }
pub enum ModuleFormat: u8 { Esm = 0, CommonJs = 1 }

pub struct Interop {
    kind: ModuleKind,
    export_rule: SyntheticExportRule,
    require_result: RequireResult,
    loader_returns_namespace: bool = false,

    static const RUNTIME: Interop = Interop.new(.Runtime, .RuntimeModule, .DefaultExport);
    static const RUNTIME_SOURCE: Interop = Interop.new(.RuntimeSource, .RuntimeModule, .DefaultExport);
    static const UNCOMPILED_CODE: Interop = Interop.new(.External, .None, .Namespace);
    static const HOST_VALUE: Interop = Interop.new(.External, .RuntimeModule, .DefaultExport);
    static const ES_MODULE: Interop = Interop.new(.SourceText, .None, .Namespace);
    static const INNER_MODULE: Interop = Interop.new(.CommonJs, .None, .ModuleExports);

    static fn new(kind: ModuleKind, export_rule: SyntheticExportRule, require_result: RequireResult): Interop {
        return Interop{
            kind: kind,
            export_rule: export_rule,
            require_result: require_result,
            loader_returns_namespace: false,
        };
    }

    static fn ofExternal(kind: ExternalKind): Interop {
        return switch (kind) {
            .UncompiledCode => Interop.UNCOMPILED_CODE,
            .HostValue => Interop.HOST_VALUE,
        };
    }

    fn hasExportTable(): bool {
        return _.kind == .SourceText || _.kind == .Data;
    }

    fn eql(other: Interop): bool {
        return _.kind == other.kind
            && _.export_rule == other.export_rule
            && _.require_result == other.require_result
            && _.loader_returns_namespace == other.loader_returns_namespace;
    }
}

pub struct InteropFilesView {
    ctx: *!?,
    role_fn: *const fn (*!?, FileId): FileRole,
    has_default_export_fn: *const fn (*!?, FileId): bool,
    module_format_fn: *const fn (*!?, FileId): ModuleFormat,
    is_package_type_module_fn: *const fn (*!?, FileId): bool,

    fn role(file: FileId): FileRole { return _.role_fn(_.ctx, file); }
    fn hasDefaultExport(file: FileId): bool { return _.has_default_export_fn(_.ctx, file); }
    fn moduleFormat(file: FileId): ModuleFormat { return _.module_format_fn(_.ctx, file); }
    fn isPackageTypeModule(file: FileId): bool { return _.is_package_type_module_fn(_.ctx, file); }
}

pub fn fileInterop(files: *const InteropFilesView, sources: *const Sources, file: FileId): Interop {
    switch (files.role(file)) {
        .TypesOnly => return Interop.ES_MODULE,
        .Checked, .Inferred => {},
    }
    return switch (sources.kind(file)) {
        .RuntimeFunctions, .TypesOnly => Interop.ES_MODULE,
        .RuntimeModule mod => if (builtins_table.isEsModule(mod)) Interop.ES_MODULE else Interop.RUNTIME_SOURCE,
        .Data => dataModuleInterop(files, file),
        .Program => programFileInterop(files, file),
    };
}

fn dataModuleInterop(files: *const InteropFilesView, file: FileId): Interop {
    const require_result: RequireResult = if (files.hasDefaultExport(file)) .DefaultExport else .Namespace;
    return Interop.new(.Data, .None, require_result);
}

fn programFileInterop(files: *const InteropFilesView, file: FileId): Interop {
    return switch (files.moduleFormat(file)) {
        .Esm => Interop.ES_MODULE,
        .CommonJs => {
            const export_rule: SyntheticExportRule = if (files.isPackageTypeModule(file))
                .CommonJsIgnoringAnnotation
            else
                .CommonJs;
            return Interop.new(.CommonJs, export_rule, .ModuleExports);
        },
    };
}
