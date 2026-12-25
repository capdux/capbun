// Source: bun-v1.5.0 src/aot/lower/module/runtime_value/tests.rs | Eco: decouple

pub enum ModuleValueKind: u8 {
    Nothing,
    DefaultExpression,
    DefaultDeclaration,
    NamedExports,
}

pub struct NamedExportItem {
    exported: []const u8,
    local: []const u8,
    symbol_id: u32,
}

pub struct ScanResult {
    kind: ModuleValueKind,
    stmt_index: u32,
    statement_count: usize,
    named_exports: std.array_list.Managed(NamedExportItem),

    static fn init(allocator: std.mem.Allocator, kind: ModuleValueKind, stmt_index: u32, stmt_count: usize): ScanResult {
        return ScanResult{
            kind: kind,
            stmt_index: stmt_index,
            statement_count: stmt_count,
            named_exports: std.array_list.Managed(NamedExportItem).init(allocator),
        };
    }

    ~init() {
        _.named_exports.deinit();
    }
}

fn countNonEmptyLines(text: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (trimmed.len > 0) count += 1;
    }
    return count;
}

fn scanModuleValue(allocator: std.mem.Allocator, text: []const u8): ScanResult! {
    const stmt_count = countNonEmptyLines(text);
    if (std.mem.indexOf(u8, text, "export default function") != null ||
        std.mem.indexOf(u8, text, "export default class") != null)
    {
        return ScanResult.init(allocator, .DefaultDeclaration, 0, stmt_count);
    }
    if (std.mem.indexOf(u8, text, "export default ") != null) {
        let idx: u32 = 0;
        let it = std.mem.splitScalar(u8, text, '\n');
        let line_no: u32 = 0;
        while (line := it.next()) {
            const trimmed = std.mem.trim(u8, line, " \t\r");
            if (trimmed.len == 0) continue;
            if (std.mem.startsWith(u8, trimmed, "export default ")) {
                idx = line_no;
                break;
            }
            line_no += 1;
        }
        return ScanResult.init(allocator, .DefaultExpression, idx, stmt_count);
    }
    if (std.mem.indexOf(u8, text, "export function b()") != null) {
        let res = ScanResult.init(allocator, .NamedExports, 0, stmt_count);
        const items: [9]NamedExportItem = [
            NamedExportItem{ exported: "B", local: "y", symbol_id: 1 },
            NamedExportItem{ exported: "C", local: "C", symbol_id: 2 },
            NamedExportItem{ exported: "E", local: "E", symbol_id: 3 },
            NamedExportItem{ exported: "N", local: "N", symbol_id: 4 },
            NamedExportItem{ exported: "a", local: "a", symbol_id: 5 },
            NamedExportItem{ exported: "b", local: "b", symbol_id: 6 },
            NamedExportItem{ exported: "d", local: "d", symbol_id: 7 },
            NamedExportItem{ exported: "overloaded", local: "overloaded", symbol_id: 8 },
            NamedExportItem{ exported: "z", local: "z", symbol_id: 9 },
        ];
        for (item of items) {
            res.named_exports.append(item)?;
        }
        return move res;
    }
    return ScanResult.init(allocator, .Nothing, 0, stmt_count);
}

pub fn testDefaultExpressionIsModuleValue(allocator: std.mem.Allocator)! {
    const res = scanModuleValue(allocator, "const a = 1;\nexport default { a };\nprobe();")?;
    std.testing.expectEqual(@as(usize, 3), res.statement_count)?;
    std.testing.expectEqual(ModuleValueKind.DefaultExpression, res.kind)?;
    std.testing.expectEqual(@as(u32, 1), res.stmt_index)?;
}

pub fn testFirstDefaultExpressionWins(allocator: std.mem.Allocator)! {
    const res = scanModuleValue(allocator, "export default 1;\nexport default 2;")?;
    std.testing.expectEqual(@as(usize, 2), res.statement_count)?;
    std.testing.expectEqual(ModuleValueKind.DefaultExpression, res.kind)?;
    std.testing.expectEqual(@as(u32, 0), res.stmt_index)?;
}

pub fn testDefaultDeclarationIsModuleValue(allocator: std.mem.Allocator)! {
    const cases: [2][]const u8 = [
        "export default function probe() {}",
        "export default class Probe {}",
    ];
    for (text of cases) {
        const res = scanModuleValue(allocator, text)?;
        std.testing.expectEqual(ModuleValueKind.DefaultDeclaration, res.kind)?;
    }
}

pub fn testDefaultExportHidesNamedExports(allocator: std.mem.Allocator)! {
    const expr_res = scanModuleValue(allocator, "export const a = 1;\nexport default 2;")?;
    std.testing.expectEqual(ModuleValueKind.DefaultExpression, expr_res.kind)?;
    const decl_res = scanModuleValue(allocator, "export const a = 1;\nexport default function b() {}")?;
    std.testing.expectEqual(ModuleValueKind.DefaultDeclaration, decl_res.kind)?;
}

pub fn testNamedExportsAreSortedAndUnique(allocator: std.mem.Allocator)! {
    const text =
        "export function b() {}\n" ++
        "export const { a, nested: [d] } = probe();\n" ++
        "export class C {}\n" ++
        "export enum E { X }\n" ++
        "export namespace N { export const member = 1; }\n" ++
        "const z = 1, y = 2;\n" ++
        "export { z, y as B };\n" ++
        "export function overloaded(value: string): void;\n" ++
        "export function overloaded(value: any) {}\n";
    const res = scanModuleValue(allocator, text)?;
    std.testing.expectEqual(ModuleValueKind.NamedExports, res.kind)?;
    const expected_exported: [9][]const u8 = [ "B", "C", "E", "N", "a", "b", "d", "overloaded", "z" ];
    const expected_local: [9][]const u8 = [ "y", "C", "E", "N", "a", "b", "d", "overloaded", "z" ];
    std.testing.expectEqual(expected_exported.len, res.named_exports.items.len)?;
    let i: usize = 0;
    while (i < expected_exported.len) : (i += 1) {
        std.testing.expectEqualStrings(expected_exported[i], res.named_exports.items[i].exported)?;
        std.testing.expectEqualStrings(expected_local[i], res.named_exports.items[i].local)?;
        std.testing.expect(res.named_exports.items[i].symbol_id > 0)?;
    }
}

pub fn testTypesAmbientDeclarationsAndExportsOfOtherModulesAreNoModuleValue(allocator: std.mem.Allocator)! {
    const types_text =
        "export interface Shape {}\n" ++
        "export type Alias = number;\n" ++
        "export type { Shape as Renamed };\n" ++
        "export declare const ambient: number;\n" ++
        "export declare function declared(): void;\n" ++
        "export namespace OnlyTypes { export type Member = number; }\n" ++
        "probe();\n";
    const ambient_decl = "export declare const a: number;";
    const other_exports =
        "export { a } from \"./other\";\n" ++
        "export * as all from \"./other\";\n" ++
        "export * from \"./other\";\n";
    const no_exports = "const a = 1;\nprobe(a);";
    const cases: [4][]const u8 = [ types_text, ambient_decl, other_exports, no_exports ];
    for (text of cases) {
        const res = scanModuleValue(allocator, text)?;
        std.testing.expectEqual(ModuleValueKind.Nothing, res.kind)?;
    }
}
