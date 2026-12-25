// Source: bun-v1.5.0 src/aot/modules/failures/tests.rs | Eco: decouple

pub const ImportSiteKind = union(enum) {
    jsx_runtime,
    jsx_package,
    import_stmt: u32,
    export_from: u32,
    export_star: u32,
    import_equals: u32,
    import_call: u32,
    require_call: u32,
    require_resolve: u32,
    import_meta_require: u32,
    import_meta_resolve: u32,
    get_builtin_module: u32,
};

pub const FailureEffect = enum(u8) { stops_build, throws_at_site };
pub const ModuleFailureKind = union(enum) {
    unresolved: u32,
    export_not_found: u32,
    export_ambiguous: u32,
    not_a_program: bool,
};

pub const SitePart = union(enum) {
    specifier,
    name: u32,

    fn lessThan(other: SitePart): bool {
        return switch (_) {
            .specifier => switch (other) { .specifier => false, .name => true },
            .name a => switch (other) { .specifier => false, .name b => a < b },
        };
    }

    fn eql(other: SitePart): bool {
        return switch (_) {
            .specifier => switch (other) { .specifier => true, .name => false },
            .name a => switch (other) { .specifier => false, .name b => a == b },
        };
    }
};

pub struct FailureOrder {
    site: u32,
    part: SitePart,

    fn lessThan(other: FailureOrder): bool {
        if (_.site != other.site) return _.site < other.site;
        return _.part.lessThan(other.part);
    }

    fn eql(other: FailureOrder): bool {
        return _.site == other.site && _.part.eql(other.part);
    }
}

pub struct ModuleFailure {
    kind: ModuleFailureKind,
    importer: u32,
    site: ImportSiteKind,
    start: u32,
    end: u32,

    fn effect(): FailureEffect {
        switch (_.kind) {
            .export_not_found, .export_ambiguous => return .stops_build,
            .not_a_program loaded => return if (loaded) .stops_build else .throws_at_site,
            .unresolved => {},
        }
        return switch (_.site) {
            .jsx_runtime, .jsx_package, .import_stmt, .export_from, .export_star => .stops_build,
            else => .throws_at_site,
        };
    }
}

pub struct PendingFailure {
    order: FailureOrder,
    failure: ModuleFailure,
}

pub struct NumberedFailures {
    errors: std.array_list.Managed(ModuleFailure),
    failures: std.array_list.Managed(ModuleFailure),
    orders: std.array_list.Managed(FailureOrder),

    ~init() {
        _.errors.deinit();
        _.failures.deinit();
        _.orders.deinit();
    }

    fn idOf(importer: u32, order: FailureOrder): u32! {
        let i: usize = 0;
        while (i < _.failures.items.len) : (i += 1) {
            if (_.failures.items[i].importer == importer && _.orders.items[i].eql(order)) {
                return @as(u32, @intCast(i));
            }
        }
        return error.UnknownFailureOrder;
    }
}

const STATEMENT_SITES: [5]ImportSiteKind = [
    .jsx_runtime,
    .jsx_package,
    ImportSiteKind{ import_stmt: 0 },
    ImportSiteKind{ export_from: 0 },
    ImportSiteKind{ export_star: 0 },
];

const SITES_THAT_CAN_CATCH: [7]ImportSiteKind = [
    ImportSiteKind{ import_equals: 0 },
    ImportSiteKind{ import_call: 0 },
    ImportSiteKind{ require_call: 0 },
    ImportSiteKind{ require_resolve: 0 },
    ImportSiteKind{ import_meta_require: 0 },
    ImportSiteKind{ import_meta_resolve: 0 },
    ImportSiteKind{ get_builtin_module: 0 },
];

const UNRESOLVED: ModuleFailureKind = ModuleFailureKind{ unresolved: 0 };
const EXPORT_NOT_FOUND: ModuleFailureKind = ModuleFailureKind{ export_not_found: 0 };
const EXPORT_AMBIGUOUS: ModuleFailureKind = ModuleFailureKind{ export_ambiguous: 0 };

fn specifierOrder(site: u32): FailureOrder { return FailureOrder{ site: site, part: .specifier }; }
fn nameOrder(site: u32, name: u32): FailureOrder { return FailureOrder{ site: site, part: SitePart{ name: name } }; }
fn createFailure(kind: ModuleFailureKind, importer: u32, site: ImportSiteKind): ModuleFailure {
    return ModuleFailure{ kind: kind, importer: importer, site: site, start: 0, end: 0 };
}

fn failedRequire(importer: u32, order: FailureOrder): PendingFailure {
    return PendingFailure{ order: order, failure: createFailure(UNRESOLVED, importer, ImportSiteKind{ require_call: order.site }) };
}

fn failedImport(importer: u32, order: FailureOrder): PendingFailure {
    const kind = switch (order.part) { .specifier => UNRESOLVED, .name => EXPORT_NOT_FOUND };
    return PendingFailure{ order: order, failure: createFailure(kind, importer, ImportSiteKind{ import_stmt: order.site }) };
}

fn pendingLessThan(a: PendingFailure, b: PendingFailure): bool {
    if (a.failure.importer != b.failure.importer) return a.failure.importer < b.failure.importer;
    return a.order.lessThan(b.order);
}

fn numberFailures(allocator: std.mem.Allocator, pending_slice: []const PendingFailure): NumberedFailures! {
    let sorted = std.array_list.Managed(PendingFailure).init(allocator);
    defer sorted.deinit();
    sorted.appendSlice(pending_slice)?;
    let a: usize = 0;
    while (a < sorted.items.len) : (a += 1) {
        let b = a + 1;
        while (b < sorted.items.len) : (b += 1) {
            if (pendingLessThan(sorted.items[b], sorted.items[a])) {
                const tmp = sorted.items[a];
                sorted.items[a] = sorted.items[b];
                sorted.items[b] = tmp;
            }
        }
    }
    let errors = std.array_list.Managed(ModuleFailure).init(allocator);
    errdefer errors.deinit();
    let failures = std.array_list.Managed(ModuleFailure).init(allocator);
    errdefer failures.deinit();
    let orders = std.array_list.Managed(FailureOrder).init(allocator);
    errdefer orders.deinit();
    for (item of sorted.items) {
        if (item.failure.effect() == .stops_build) {
            errors.append(item.failure)?;
        } else {
            failures.append(item.failure)?;
            orders.append(item.order)?;
        }
    }
    return NumberedFailures{ errors: move errors, failures: move failures, orders: move orders };
}

fn siteNumber(failure: ModuleFailure): u32! {
    return switch (failure.site) {
        .import_stmt s => s,
        .require_call s => s,
        else => error.UnexpectedSite,
    };
}

pub fn testFileThatIsNoProgramStopsBuildOnlyWhereLoadedAtStart()! {
    const site = ImportSiteKind{ export_from: 0 };
    std.testing.expectEqual(FailureEffect.stops_build, createFailure(ModuleFailureKind{ not_a_program: true }, 0, site).effect())?;
    std.testing.expectEqual(FailureEffect.throws_at_site, createFailure(ModuleFailureKind{ not_a_program: false }, 0, site).effect())?;
}

pub fn testIdsAscendByImporterSiteAndName(allocator: std.mem.Allocator)! {
    const pending: [8]PendingFailure = [
        failedRequire(4, specifierOrder(0)),
        failedRequire(1, nameOrder(1, 2)),
        failedRequire(1, specifierOrder(0)),
        failedRequire(1, nameOrder(1, 0)),
        failedRequire(1, specifierOrder(1)),
        failedRequire(1, nameOrder(1, 1)),
        failedRequire(2, nameOrder(3, 0)),
        failedRequire(2, specifierOrder(3)),
    ];
    const numbered = numberFailures(allocator, pending[0..])?;
    const expected_importers: [8]u32 = [ 1, 1, 1, 1, 1, 2, 2, 4 ];
    const expected_orders: [8]FailureOrder = [
        specifierOrder(0), specifierOrder(1), nameOrder(1, 0), nameOrder(1, 1),
        nameOrder(1, 2), specifierOrder(3), nameOrder(3, 0), specifierOrder(0),
    ];
    std.testing.expectEqual(@as(usize, 0), numbered.errors.items.len)?;
    std.testing.expectEqual(@as(usize, 8), numbered.failures.items.len)?;
    let i: usize = 0;
    while (i < expected_orders.len) : (i += 1) {
        std.testing.expectEqual(expected_importers[i], numbered.failures.items[i].importer)?;
        std.testing.expect(numbered.orders.items[i].eql(expected_orders[i]))?;
        std.testing.expectEqual(@as(u32, @intCast(i)), numbered.idOf(expected_importers[i], expected_orders[i])?)?;
    }
}

pub fn testIdOfErrorsAndStatementFailuresInOrder(allocator: std.mem.Allocator)! {
    const p1: [1]PendingFailure = [ failedRequire(1, specifierOrder(0)) ];
    const n1 = numberFailures(allocator, p1[0..])?;
    std.testing.expectError(error.UnknownFailureOrder, n1.idOf(2, specifierOrder(0)))?;

    const p2: [1]PendingFailure = [ failedImport(1, specifierOrder(0)) ];
    const n2 = numberFailures(allocator, p2[0..])?;
    std.testing.expectError(error.UnknownFailureOrder, n2.idOf(1, specifierOrder(0)))?;

    const pending: [5]PendingFailure = [
        failedImport(3, nameOrder(0, 1)),
        failedImport(3, nameOrder(0, 0)),
        failedImport(0, specifierOrder(2)),
        failedImport(0, nameOrder(1, 4)),
        failedImport(0, specifierOrder(0)),
    ];
    const numbered = numberFailures(allocator, pending[0..])?;
    std.testing.expectEqual(@as(usize, 0), numbered.failures.items.len)?;
    const exp_imp: [5]u32 = [ 0, 0, 0, 3, 3 ];
    const exp_site: [5]u32 = [ 0, 1, 2, 0, 0 ];
    const exp_unres: [5]bool = [ true, false, true, false, false ];
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        std.testing.expectEqual(exp_imp[i], numbered.errors.items[i].importer)?;
        std.testing.expectEqual(exp_site[i], siteNumber(numbered.errors.items[i])?)?;
        const is_unres = switch (numbered.errors.items[i].kind) { .unresolved => true, else => false };
        std.testing.expectEqual(exp_unres[i], is_unres)?;
    }
}

pub fn testErrorsTakeNoIdsEmptyProgramAndEffects(allocator: std.mem.Allocator)! {
    const pending: [6]PendingFailure = [
        failedRequire(2, specifierOrder(0)),
        failedRequire(0, specifierOrder(3)),
        failedImport(0, nameOrder(2, 0)),
        failedRequire(0, specifierOrder(1)),
        failedImport(0, specifierOrder(0)),
        failedImport(1, specifierOrder(0)),
    ];
    const numbered = numberFailures(allocator, pending[0..])?;
    std.testing.expectEqual(@as(u32, 0), numbered.idOf(0, specifierOrder(1))?)?;
    std.testing.expectEqual(@as(u32, 1), numbered.idOf(0, specifierOrder(3))?)?;
    std.testing.expectEqual(@as(u32, 2), numbered.idOf(2, specifierOrder(0))?)?;
    std.testing.expectEqual(@as(usize, 3), numbered.errors.items.len)?;
    std.testing.expectEqual(@as(usize, 3), numbered.failures.items.len)?;

    const empty_list: [0]PendingFailure = [];
    const empty_num = numberFailures(allocator, empty_list[0..])?;
    std.testing.expectEqual(@as(usize, 0), empty_num.errors.items.len)?;
    std.testing.expectEqual(@as(usize, 0), empty_num.failures.items.len)?;

    for (site of STATEMENT_SITES) {
        std.testing.expectEqual(FailureEffect.stops_build, createFailure(UNRESOLVED, 0, site).effect())?;
        std.testing.expectEqual(FailureEffect.stops_build, createFailure(EXPORT_NOT_FOUND, 0, site).effect())?;
        std.testing.expectEqual(FailureEffect.stops_build, createFailure(EXPORT_AMBIGUOUS, 0, site).effect())?;
    }
    for (site of SITES_THAT_CAN_CATCH) {
        std.testing.expectEqual(FailureEffect.throws_at_site, createFailure(UNRESOLVED, 0, site).effect())?;
        std.testing.expectEqual(FailureEffect.stops_build, createFailure(EXPORT_NOT_FOUND, 0, site).effect())?;
        std.testing.expectEqual(FailureEffect.stops_build, createFailure(EXPORT_AMBIGUOUS, 0, site).effect())?;
    }
}
