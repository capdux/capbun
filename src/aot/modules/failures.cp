// Source: bun-v1.5.0 src/aot/modules/failures.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const Atom = u32;

pub struct InnerModuleRef { file: FileId, index: u32 }
pub struct ExternalModuleRef { specifier: Atom, kind: u8 }
pub struct ExportStatement { export_name: Atom, specifier: Atom }
pub struct ModuleFailureId { raw: u32 }

pub union(enum) ModuleRef {
    File: FileId,
    Inner: InnerModuleRef,
    Facade: FileId,
    Check: FileId,
    Runtime: RuntimeModule,
    External: ExternalModuleRef,

    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .File a => switch (other) { .File b => a.raw == b.raw, else => false },
            .Inner a => switch (other) { .Inner b => a.file.raw == b.file.raw && a.index == b.index, else => false },
            .Facade a => switch (other) { .Facade b => a.raw == b.raw, else => false },
            .Check a => switch (other) { .Check b => a.raw == b.raw, else => false },
            .Runtime a => switch (other) { .Runtime b => a == b, else => false },
            .External a => switch (other) { .External b => a.specifier == b.specifier && a.kind == b.kind, else => false },
        };
    }
}

pub enum CodeFailure: u8 {
    NotFound = 0, QueryString = 1, PackageExports = 2, PackageImports = 3, Other = 4,
    fn isRefusalOfPackageJson(): bool { return _ == .PackageExports || _ == .PackageImports; }
}

pub enum SiteForm: u8 { Declaration = 0, Load = 1, Resolve = 2, GetBuiltinModule = 3, Mock = 4 }
pub enum FailureEffect: u8 { StopsBuild = 0, ThrowsAtSite = 1 }

pub union(enum) ImportSiteKind {
    JsxRuntime: void, JsxPackage: void, Import: u32, ExportFrom: u32, ExportStar: u32,
    ImportEquals: u32, Require: u32, RequireResolve: u32, ImportMetaRequire: u32,
    ImportMetaResolve: u32, ImportCall: u32, GetBuiltinModule: u32, MockModule: u32,
    ImportByTestRunner: u32, RequireByTestRunner: u32,
}

pub fn siteForm(site: ImportSiteKind): SiteForm {
    return switch (site) {
        .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar, .ImportEquals => .Declaration,
        .Require, .ImportMetaRequire, .ImportCall, .ImportByTestRunner, .RequireByTestRunner => .Load,
        .RequireResolve, .ImportMetaResolve => .Resolve,
        .GetBuiltinModule => .GetBuiltinModule,
        .MockModule => .Mock,
    };
}

pub struct UnresolvedData { specifier: Atom, reason: CodeFailure }
pub struct NotAProgramData { is_loaded_at_start: bool, is_silent: bool }
pub struct ExportFailureData { exporter: ModuleRef, name: Atom }
pub struct ExportMayBeAbsentData { exporter: ModuleRef, name: Atom, asked_by: ExportStatement? }

pub union(enum) ModuleFailureKind {
    Unresolved: UnresolvedData,
    UnresolvedAtLoad: UnresolvedData,
    NotAProgram: NotAProgramData,
    ExportNotFound: ExportFailureData,
    ExportAmbiguous: ExportFailureData,
    ExportMayBeAbsent: ExportMayBeAbsentData,
}

pub struct ModuleFailure {
    kind: ModuleFailureKind,
    importer: FileId,
    site: ImportSiteKind,
    start: u32,
    end: u32,

    fn exporter(): ModuleRef? {
        return switch (_.kind) {
            .ExportNotFound d => d.exporter,
            .ExportAmbiguous d => d.exporter,
            .ExportMayBeAbsent d => d.exporter,
            .Unresolved, .UnresolvedAtLoad, .NotAProgram => null,
        };
    }

    fn isRefusalOfPackageJson(): bool {
        return switch (_.kind) {
            .Unresolved d => d.reason.isRefusalOfPackageJson(),
            .UnresolvedAtLoad d => d.reason.isRefusalOfPackageJson(),
            .NotAProgram, .ExportNotFound, .ExportAmbiguous, .ExportMayBeAbsent => false,
        };
    }

    fn isRefusalOfCompiler(): bool {
        return switch (_.kind) { .Unresolved d => d.reason == .QueryString, else => false };
    }

    fn effect(): FailureEffect {
        return switch (_.kind) {
            .Unresolved => {
                if (_.isRefusalOfCompiler()) return .StopsBuild;
                return switch (siteForm(_.site)) {
                    .Declaration => .StopsBuild,
                    .Load, .Resolve, .GetBuiltinModule, .Mock => .ThrowsAtSite,
                };
            },
            .NotAProgram d => if (d.is_loaded_at_start) .StopsBuild else .ThrowsAtSite,
            .ExportNotFound, .ExportAmbiguous => .StopsBuild,
            .UnresolvedAtLoad, .ExportMayBeAbsent => .ThrowsAtSite,
        };
    }
}

pub union(enum) SitePart {
    Specifier: void,
    Name: u32,
    fn order(other: SitePart): std.math.Order {
        return switch (_) {
            .Specifier => switch (other) { .Specifier => .eq, .Name => .lt },
            .Name a => switch (other) { .Specifier => .gt, .Name b => std.math.order(a, b) },
        };
    }
}

pub struct FailureOrder {
    site: u32,
    part: SitePart,
    fn order(other: FailureOrder): std.math.Order {
        const s = std.math.order(_.site, other.site);
        return if (s != .eq) s else _.part.order(other.part);
    }
}

pub struct PendingFailure { order: FailureOrder, failure: ModuleFailure }

pub struct WrittenPart {
    order: FailureOrder,
    site: ImportSiteKind,
    start: u32,
    end: u32,

    static fn new(site: usize, part: SitePart, kind: ImportSiteKind, start: u32, end: u32): WrittenPart {
        return WrittenPart{ order: FailureOrder{ site: u32(site), part: part }, site: kind, start: start, end: end };
    }

    fn fail(importer: FileId, kind: ModuleFailureKind): PendingFailure {
        return PendingFailure{
            order: _.order,
            failure: ModuleFailure{ kind: kind, importer: importer, site: _.site, start: _.start, end: _.end },
        };
    }
}

pub struct PendingFileFailures {
    importer: FileId,
    list: std.array_list.Managed(PendingFailure),
    ~init() { _.list.deinit(); }
}

pub struct FailureLists {
    errors: std.array_list.Managed(ModuleFailure),
    failures: std.array_list.Managed(ModuleFailure),
    ~init() { _.errors.deinit(); _.failures.deinit(); }
}

pub struct NumberedFailures {
    errors: std.array_list.Managed(ModuleFailure),
    failures: std.array_list.Managed(ModuleFailure),
    orders: std.array_list.Managed(FailureOrder),
    first_failure_by_file: std.array_list.Managed(u32),

    ~init() {
        _.errors.deinit();
        _.failures.deinit();
        _.orders.deinit();
        _.first_failure_by_file.deinit();
    }

    fn idOf(importer: FileId, order: FailureOrder): ModuleFailureId? {
        const idx = @as(usize, importer.raw);
        if (idx + 1 >= _.first_failure_by_file.items.len) return null;
        let lo = @as(usize, _.first_failure_by_file.items[idx]);
        let hi = @as(usize, _.first_failure_by_file.items[idx + 1]);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            switch (_.orders.items[mid].order(order)) {
                .eq => return ModuleFailureId{ raw: u32(mid) },
                .lt => lo = mid + 1,
                .gt => hi = mid,
            }
        }
        return null;
    }

    fn intoLists(move _): FailureLists {
        _.orders.deinit();
        _.first_failure_by_file.deinit();
        return FailureLists{ errors: move _.errors, failures: move _.failures };
    }
}

fn lessPendingFile(_: void, a: PendingFileFailures, b: PendingFileFailures): bool { return a.importer.raw < b.importer.raw; }
fn lessPendingFailure(_: void, a: PendingFailure, b: PendingFailure): bool { return a.order.order(b.order) == .lt; }

pub fn numberFailures(allocator: std.mem.Allocator, file_count: usize, pending: []PendingFileFailures): NumberedFailures! {
    std.mem.sort(PendingFileFailures, pending, {}, lessPendingFile);
    let numbered = NumberedFailures{
        errors: std.array_list.Managed(ModuleFailure).init(allocator),
        failures: std.array_list.Managed(ModuleFailure).init(allocator),
        orders: std.array_list.Managed(FailureOrder).init(allocator),
        first_failure_by_file: std.array_list.Managed(u32).init(allocator),
    };
    errdefer numbered.~init();
    numbered.first_failure_by_file.ensureTotalCapacity(file_count + 1)?;
    for (*entry of pending) {
        std.mem.sort(PendingFailure, entry.list.items, {}, lessPendingFailure);
        const first_failure = u32(numbered.failures.items.len);
        const target_len = @as(usize, entry.importer.raw) + 1;
        while (numbered.first_failure_by_file.items.len < target_len) numbered.first_failure_by_file.append(first_failure)?;
        for (item of entry.list.items) {
            switch (item.failure.effect()) {
                .StopsBuild => numbered.errors.append(item.failure)?,
                .ThrowsAtSite => { numbered.failures.append(item.failure)?; numbered.orders.append(item.order)?; },
            }
        }
    }
    const failure_count = u32(numbered.failures.items.len);
    while (numbered.first_failure_by_file.items.len < file_count + 1) numbered.first_failure_by_file.append(failure_count)?;
    return move numbered;
}
