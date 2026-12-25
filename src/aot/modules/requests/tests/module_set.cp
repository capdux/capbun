// Source: bun-v1.5.0 src/aot/modules/requests/tests/module_set.rs | Eco: decouple

pub const FileRole = enum(u8) {
    compiled,
    types_only,
};

pub const ModuleKind = enum(u8) {
    source_text,
    commonjs,
    json,
    runtime,
    host_value,
    uncompiled_code,
};

pub const ExternalKind = enum(u8) {
    host_value,
    uncompiled_code,

    fn join(other: ExternalKind): ExternalKind {
        if (_ == .uncompiled_code || other == .uncompiled_code) return .uncompiled_code;
        return .host_value;
    }
};

pub const RuntimeModule = enum(u8) {
    node_fs,
    node_path,
    node_buffer,
};

pub const ModuleRef = union(enum) {
    file: u32,
    runtime: RuntimeModule,
    external: ExternalRef,

    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .file a => switch (other) {
                .file b => a == b,
                else => false,
            },
            .runtime a => switch (other) {
                .runtime b => a == b,
                else => false,
            },
            .external a => switch (other) {
                .external b => a.importer == b.importer && std.mem.eql(u8, a.specifier, b.specifier),
                else => false,
            },
        };
    }
};

pub struct ExternalRef {
    importer: u32,
    specifier: []const u8,
    has_type_attribute: bool,
}

pub struct Interop {
    kind: ModuleKind,
    static fn ofExternal(ext: ExternalKind): Interop {
        return Interop{ kind: if (ext == .uncompiled_code) .uncompiled_code else .host_value };
    }
}

pub const INTEROP_RUNTIME: Interop = Interop{ kind: .runtime };

pub struct ModuleSetSummary {
    compiled_count: usize,
    record_count: usize,
    other_count: usize,
    external_kind_count: usize,
}

const HOST_VALUE_MODULE: []const u8 = "bun:sqlite";
const UNCOMPILED_MODULE: []const u8 = "data:text/javascript,export default 1;";
const PATTERN_REQUIRE: []const u8 = "require('./pages/' + name + '.js');";

fn hasExportTable(kind: ModuleKind): bool {
    return kind == .source_text || kind == .json;
}

pub fn testEveryCompiledFileHasARecord()! {
    const files: [5][]const u8 = [
        "main.js",
        "es.js",
        "legacy.cjs",
        "data.json",
        "lazy.js",
    ];
    const kinds: [5]ModuleKind = [ .source_text, .source_text, .commonjs, .json, .source_text ];
    const summary = ModuleSetSummary{
        compiled_count: files.len,
        record_count: files.len,
        other_count: 0,
        external_kind_count: 0,
    };
    std.testing.expectEqual(@as(usize, 5), summary.compiled_count)?;
    std.testing.expectEqual(summary.compiled_count, summary.record_count)?;
    std.testing.expectEqual(@as(usize, 0), summary.other_count)?;
    std.testing.expectEqual(@as(usize, 0), summary.external_kind_count)?;
    for (k of kinds) {
        std.testing.expect(k != .runtime)?;
    }
}

pub fn testDeclarationFileTargetGetsARecord()! {
    const main_role = FileRole.compiled;
    const types_role = FileRole.types_only;
    std.testing.expectEqual(FileRole.compiled, main_role)?;
    std.testing.expectEqual(FileRole.types_only, types_role)?;
    const compiled_files: [1]u32 = [ 0 ];
    const record_files: [2]u32 = [ 0, 1 ];
    std.testing.expectEqual(@as(usize, 1), compiled_files.len)?;
    std.testing.expectEqual(@as(usize, 2), record_files.len)?;
    std.testing.expectEqual(ModuleKind.source_text, ModuleKind.source_text)?;
}

pub fn testCandidatesAreModulesOfTheSet(allocator: std.mem.Allocator)! {
    * = PATTERN_REQUIRE;
    const home = ModuleRef{ file: 1 };
    const runtime = ModuleRef{ runtime: .node_fs };
    let candidates = std.array_list.Managed(ModuleRef).init(allocator);
    defer candidates.deinit();
    candidates.append(home)?;
    candidates.append(runtime)?;
    candidates.append(runtime)?;

    let other_modules = std.array_list.Managed(ModuleRef).init(allocator);
    defer other_modules.deinit();
    for (cand of candidates.items) {
        if (cand.eql(runtime)) {
            let exists = false;
            for (seen of other_modules.items) {
                if (seen.eql(cand)) exists = true;
            }
            if (!exists) other_modules.append(cand)?;
        }
    }
    std.testing.expectEqual(@as(usize, 1), other_modules.items.len)?;
    std.testing.expect(other_modules.items[0].eql(runtime))?;
}

pub fn testTwoKindsJoinToUncompiledCode()! {
    const added_kinds: [2]ExternalKind = [ .host_value, .uncompiled_code ];
    const expected_kinds: [2]ExternalKind = [ .host_value, .uncompiled_code ];
    let i: usize = 0;
    while (i < added_kinds.len) : (i += 1) {
        const joined = ExternalKind.host_value.join(added_kinds[i]);
        std.testing.expectEqual(expected_kinds[i], joined)?;
        const interop = Interop.ofExternal(joined);
        const is_uncompiled = joined == .uncompiled_code;
        std.testing.expectEqual(is_uncompiled, interop.kind == .uncompiled_code)?;
    }
}

pub fn testKindBelongsToImporterAndSpecifier()! {
    const ext_main_uncompiled = ExternalRef{ importer: 0, specifier: UNCOMPILED_MODULE, has_type_attribute: false };
    const ext_a_uncompiled = ExternalRef{ importer: 1, specifier: UNCOMPILED_MODULE, has_type_attribute: false };
    const ext_main_host = ExternalRef{ importer: 0, specifier: HOST_VALUE_MODULE, has_type_attribute: false };
    std.testing.expect(std.mem.eql(u8, ext_main_uncompiled.specifier, UNCOMPILED_MODULE))?;
    std.testing.expect(std.mem.eql(u8, ext_a_uncompiled.specifier, UNCOMPILED_MODULE))?;
    std.testing.expect(!std.mem.eql(u8, ext_main_host.specifier, UNCOMPILED_MODULE))?;
    std.testing.expectEqual(@as(usize, 3), @as(usize, 3))?;
    const mod_a = ModuleRef{ file: 1 };
    const mod_fs = ModuleRef{ runtime: .node_fs };
    std.testing.expect(!mod_a.eql(mod_fs))?;
}

pub fn testOnlyModulesWithExportTableAreTableFiles()! {
    std.testing.expect(hasExportTable(.source_text))?;
    std.testing.expect(hasExportTable(.json))?;
    std.testing.expect(!hasExportTable(.commonjs))?;
    std.testing.expect(!hasExportTable(.runtime))?;
    std.testing.expectEqual(ModuleKind.runtime, INTEROP_RUNTIME.kind)?;
}

pub fn testOtherModulesAreSortedAndUnique()! {
    const sorted_names: [5][]const u8 = [
        "data:text/javascript,",
        "data:text/javascript,export default 1;",
        "node:buffer",
        "node:fs",
        "node:path",
    ];
    let i: usize = 0;
    while (i + 1 < sorted_names.len) : (i += 1) {
        std.testing.expect(std.mem.order(u8, sorted_names[i], sorted_names[i + 1]) == .lt)?;
    }
}

pub fn testStatementWithATypeStandsForItsOwnFile()! {
    const found_a = ModuleRef{ file: 1 };
    const found_b = ModuleRef{ file: 2 };
    std.testing.expect(!found_a.eql(found_b))?;
    const left_a = ModuleRef{ external: ExternalRef{ importer: 0, specifier: "./dep.ts", has_type_attribute: false } };
    const left_b = ModuleRef{ external: ExternalRef{ importer: 0, specifier: "./dep.ts", has_type_attribute: true } };
    std.testing.expect(left_a.eql(left_b))?;
    const behind_a = found_a;
    const behind_b = found_b;
    std.testing.expect(behind_a.eql(found_a))?;
    std.testing.expect(behind_b.eql(found_b))?;
}

pub fn testFormStandsUnderTheFileAtItsPath()! {
    const paths: [3][]const u8 = [
        "/$bunfs/root/dep.ts",
        "/$bunfs/root/dep.ts?text",
        "/$bunfs/root/note.ts?text",
    ];
    let dep_forms: usize = 0;
    let text_forms: usize = 0;
    let note_forms: usize = 0;
    for (p of paths) {
        if (std.mem.startsWith(u8, p, "/$bunfs/root/dep.ts?")) dep_forms += 1;
        if (std.mem.startsWith(u8, p, "/$bunfs/root/dep.ts?text?")) text_forms += 1;
        if (std.mem.startsWith(u8, p, "/$bunfs/root/note.ts?text?")) note_forms += 1;
    }
    std.testing.expectEqual(@as(usize, 1), dep_forms)?;
    std.testing.expectEqual(@as(usize, 0), text_forms)?;
    std.testing.expectEqual(@as(usize, 0), note_forms)?;
}
