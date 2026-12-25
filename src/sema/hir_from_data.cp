// Source: bun-v1.5.0 src/sema/hir_from_data.rs | Eco: standalone
//! Data-driven HIR module descriptors (`DataValue`, `DataModule`, `HostValue`, `DataModuleTree`).

pub type Atom = u32;
pub type ExprId = u32;

/// Prefix marking database paths anchored to the bundle folder.
pub const FOLDER_OF_DATABASE: []const u8 = "bun-folder-of-database:";

/// Storage location for an imported SQLite database module.
pub enum DatabasePlace: u8 {
    Disk,
    Executable,
    WorkingDirectory,

    fn isDisk(): bool {
        return _ == .Disk;
    }

    fn isExecutable(): bool {
        return _ == .Executable;
    }

    fn isWorkingDirectory(): bool {
        return _ == .WorkingDirectory;
    }
}

/// Key-value pair inside a `DataValue.Object` slice.
pub struct DataObjectEntry {
    key: Atom = 0,
    value: DataValue = .Undefined,
}

/// Temporal literal descriptor (`class` name and serialized text).
pub struct TemporalData {
    class_name: Atom = 0,
    text: Atom = 0,
}

/// Static JavaScript data value synthesized into a HIR module.
pub union(enum) DataValue {
    Undefined,
    Null,
    Boolean: bool,
    Number: f64,
    String: Atom,
    BigInt: Atom,
    Array: []const DataValue,
    Object: []const DataObjectEntry,
    Temporal: TemporalData,

    fn isUndefined(): bool {
        return switch (_) {
            .Undefined => true,
            else => false,
        };
    }

    fn isNull(): bool {
        return switch (_) {
            .Null => true,
            else => false,
        };
    }

    fn isPrimitive(): bool {
        return switch (_) {
            .Array, .Object, .Temporal => false,
            else => true,
        };
    }
}

/// Payload for `DataModule.Value`.
pub struct DataValueModule {
    default_value: *const DataValue!,
    exports_keys: bool = false,
}

/// Payload for `DataModule.Bytes`.
pub struct BytesDataModule {
    base64: Atom = 0,
}

/// Payload for `DataModule.RuntimeRequire`.
pub struct RuntimeRequireModule {
    specifier: Atom = 0,
    loader_type: Atom? = null,
    member: Atom? = null,
}

/// Payload for path-backed modules (`NativeAddon`, `EmbeddedFile`).
pub struct PathDataModule {
    path: Atom = 0,
}

/// Payload for `DataModule.Database`.
pub struct DatabaseDataModule {
    path: Atom = 0,
    place: DatabasePlace = .Disk,
}

/// Synthetic module descriptor built from host data instead of JS/TS source.
pub union(enum) DataModule {
    Value: DataValueModule,
    MarkedDefault: *const DataValue!,
    Bytes: BytesDataModule,
    RuntimeRequire: RuntimeRequireModule,
    NativeAddon: PathDataModule,
    EmbeddedFile: PathDataModule,
    FileInPlace: *const DataValue!,
    Database: DatabaseDataModule,
    Page,
}

/// Host value attached to a synthesized HIR expression.
pub union(enum) HostValue {
    Data: *const DataValue!,
    Deferred,

    fn isDeferred(): bool {
        return switch (_) {
            .Deferred => true,
            else => false,
        };
    }
}

/// Mapping from a synthesized `ExprId` to its `HostValue`.
pub struct HostValueEntry {
    expr: ExprId = 0,
    value: HostValue = .Deferred,
}

/// Lightweight file kind tag matching `bun_sema::hir::FileKind`.
pub enum HirFileKind: u8 {
    Js,
    Jsx,
    Ts,
    Tsx,
    Dts,
    Json,
}

/// Standalone handle representing a synthesized or parsed `hir::File`.
pub struct HirFileRef {
    ptr: *!? = null,
    kind: HirFileKind = .Js,
}

/// Synthesized HIR file together with its attached host values.
pub struct DataModuleTree {
    file: HirFileRef = HirFileRef{},
    host_values: []const HostValueEntry = [],

    static fn fromFile(file: HirFileRef): DataModuleTree {
        return DataModuleTree{
            file: file,
            host_values: [],
        };
    }
}

/// Builder callback mirroring `builder::build(module, atoms, arena)`.
pub const ModuleBuilderFn = *const fn (*const DataModule!, *!?, *!?) DataModuleTree;

/// Builds a `DataModuleTree` from `module` by delegating to `builder_fn`.
pub fn moduleFromData(
    module: *const DataModule!,
    atoms: *!?,
    arena: *!?,
    builder_fn: ModuleBuilderFn,
): DataModuleTree {
    return builder_fn(module, atoms, arena);
}
