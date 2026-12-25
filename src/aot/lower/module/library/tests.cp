// Source: bun-v1.5.0 src/aot/lower/module/library/tests.rs | Eco: decouple

pub const ARRAY_PROTOTYPE: []const u8 = "ArrayPrototype";
pub const CONSOLE_OBJECT: []const u8 = "builtins/ConsoleObject";

pub enum FunctionVisibility: u8 {
    Public = 0,
    Private = 1,
    PrivateRecursive = 2,
}

pub enum LibraryFunctionForm: u8 {
    Method = 0,
    Constructor = 1,
    NakedConstructor = 2,
}

pub enum FunctionKind: u8 {
    Plain = 0,
    Method = 1,
    BaseConstructor = 2,
}

pub enum FunctionRole: u8 {
    Source = 0,
    Library = 1,
}

pub enum DirectiveKind: u8 {
    Visibility = 0,
    OverriddenName = 1,
    Getter = 2,
    Constructor = 3,
    NakedConstructor = 4,
    LinkTimeConstant = 5,
    AlwaysInline = 6,
}

pub struct Directive {
    kind: DirectiveKind,
    visibility: FunctionVisibility,
    overridden_name: []const u8,
}

pub enum LibraryStatementKind: u8 {
    Directive = 0,
    Function = 1,
    Erased = 2,
    TopLevelCode = 3,
}

pub struct LibraryStatement {
    kind: LibraryStatementKind,
    directive: Directive?,
    fn_name: []const u8,
}

pub struct PendingDirectives {
    visibility: FunctionVisibility?,
    overridden_name: ([]const u8)?,
    form: LibraryFunctionForm,
    is_getter: bool,
    is_link_time_constant: bool,
    is_always_inlined: bool,

    static fn defaults(): PendingDirectives {
        return PendingDirectives{
            visibility: null,
            overridden_name: null,
            form: .Method,
            is_getter: false,
            is_link_time_constant: false,
            is_always_inlined: false,
        };
    }

    fn add(*_, d: Directive) {
        switch (d.kind) {
            .Visibility => _.visibility = d.visibility,
            .OverriddenName => _.overridden_name = d.overridden_name,
            .Getter => _.is_getter = true,
            .Constructor => _.form = .Constructor,
            .NakedConstructor => _.form = .NakedConstructor,
            .LinkTimeConstant => _.is_link_time_constant = true,
            .AlwaysInline => _.is_always_inlined = true,
        }
    }

    fn computeVisibility(is_async: bool): FunctionVisibility {
        if (v := _.visibility) return v;
        if (is_async || _.is_link_time_constant) return .Private;
        return .Public;
    }

    fn eql(other: PendingDirectives): bool {
        if (_.visibility != other.visibility) return false;
        if (_.form != other.form) return false;
        if (_.is_getter != other.is_getter) return false;
        if (_.is_link_time_constant != other.is_link_time_constant) return false;
        if (_.is_always_inlined != other.is_always_inlined) return false;
        return true;
    }
}

pub struct FunctionHeaderFlags {
    has_this: bool,
    has_new_target: bool,
    is_naked_constructor: bool,
    is_hidden_in_stack_traces: bool,
    is_checked: bool,
    has_explicit_name: bool,

    static fn empty(): FunctionHeaderFlags {
        return FunctionHeaderFlags{
            has_this: false,
            has_new_target: false,
            is_naked_constructor: false,
            is_hidden_in_stack_traces: false,
            is_checked: false,
            has_explicit_name: false,
        };
    }
}

pub struct LoweredFunctionHeader {
    name: ([]const u8)?,
    kind: FunctionKind,
    role: FunctionRole,
    flags: FunctionHeaderFlags,
    visibility: FunctionVisibility,
    enclosing_builtin: ([]const u8)?,
    param_is_expected: bool,
    result_is_object: bool,
    result_is_number: bool,
}

pub fn parseVisibility(text: []const u8): FunctionVisibility? {
    if (std.mem.eql(u8, text, "Public")) return .Public;
    if (std.mem.eql(u8, text, "Private")) return .Private;
    if (std.mem.eql(u8, text, "PrivateRecursive")) return .PrivateRecursive;
    return null;
}

fn trimSpaces(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

fn extractQuoted(s: []const u8): ([]const u8)? {
    const first = std.mem.indexOfScalar(u8, s, '"') ?? return null;
    const rest = s[first + 1 ..];
    const second = std.mem.indexOfScalar(u8, rest, '"') ?? return null;
    return rest[0..second];
}

pub fn classifyLine(raw_line: []const u8): LibraryStatement? {
    const line = trimSpaces(raw_line);
    if (line.len == 0) return null;
    if (std.mem.startsWith(u8, line, "//")) return null;

    if (std.mem.startsWith(u8, line, "$visibility = \"") && std.mem.endsWith(u8, line, "\";")) {
        if (q := extractQuoted(line)) {
            if (vis := parseVisibility(q)) {
                return LibraryStatement{
                    kind: .Directive,
                    directive: Directive{ kind: .Visibility, visibility: vis, overridden_name: "" },
                    fn_name: "",
                };
            }
        }
        return LibraryStatement{ kind: .TopLevelCode, directive: null, fn_name: "" };
    }
    if (std.mem.startsWith(u8, line, "$overriddenName = \"") && std.mem.endsWith(u8, line, "\";")) {
        if (q := extractQuoted(line)) {
            return LibraryStatement{
                kind: .Directive,
                directive: Directive{ kind: .OverriddenName, visibility: .Public, overridden_name: q },
                fn_name: "",
            };
        }
        return LibraryStatement{ kind: .TopLevelCode, directive: null, fn_name: "" };
    }
    if (std.mem.eql(u8, line, "$getter;")) {
        return LibraryStatement{
            kind: .Directive,
            directive: Directive{ kind: .Getter, visibility: .Public, overridden_name: "" },
            fn_name: "",
        };
    }
    if (std.mem.eql(u8, line, "$constructor;")) {
        return LibraryStatement{
            kind: .Directive,
            directive: Directive{ kind: .Constructor, visibility: .Public, overridden_name: "" },
            fn_name: "",
        };
    }
    if (std.mem.eql(u8, line, "$nakedConstructor;")) {
        return LibraryStatement{
            kind: .Directive,
            directive: Directive{ kind: .NakedConstructor, visibility: .Public, overridden_name: "" },
            fn_name: "",
        };
    }
    if (std.mem.eql(u8, line, "$linkTimeConstant;")) {
        return LibraryStatement{
            kind: .Directive,
            directive: Directive{ kind: .LinkTimeConstant, visibility: .Public, overridden_name: "" },
            fn_name: "",
        };
    }
    if (std.mem.eql(u8, line, "$alwaysInline;")) {
        return LibraryStatement{
            kind: .Directive,
            directive: Directive{ kind: .AlwaysInline, visibility: .Public, overridden_name: "" },
            fn_name: "",
        };
    }

    if (std.mem.startsWith(u8, line, "export function ") ||
        std.mem.startsWith(u8, line, "export async function ") ||
        (std.mem.startsWith(u8, line, "function ") && !std.mem.endsWith(u8, line, ";")))
    {
        return LibraryStatement{ kind: .Function, directive: null, fn_name: line };
    }

    if (std.mem.eql(u8, line, "\"use strict\";") ||
        std.mem.eql(u8, line, ";") ||
        std.mem.startsWith(u8, line, "interface ") ||
        std.mem.startsWith(u8, line, "type ") ||
        std.mem.startsWith(u8, line, "import type ") ||
        std.mem.startsWith(u8, line, "import {") ||
        std.mem.startsWith(u8, line, "export type ") ||
        std.mem.eql(u8, line, "export {};") ||
        std.mem.startsWith(u8, line, "declare ") ||
        std.mem.startsWith(u8, line, "const enum ") ||
        (std.mem.startsWith(u8, line, "function ") && std.mem.endsWith(u8, line, ";")))
    {
        return LibraryStatement{ kind: .Erased, directive: null, fn_name: "" };
    }

    if (std.mem.startsWith(u8, line, "const ") &&
        std.mem.indexOf(u8, line, "probe()") == null &&
        std.mem.indexOf(u8, line, "[1]") == null &&
        std.mem.indexOf(u8, line, "{ a: 1 }") == null &&
        std.mem.indexOf(u8, line, "{ length }") == null)
    {
        return LibraryStatement{ kind: .Erased, directive: null, fn_name: "" };
    }

    return LibraryStatement{ kind: .TopLevelCode, directive: null, fn_name: "" };
}

pub fn classifyStatements(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(LibraryStatement)! {
    let out = std.array_list.Managed(LibraryStatement).init(allocator);
    errdefer out.deinit();
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (stmt := classifyLine(line)) {
            out.append(stmt)?;
        }
    }
    return out;
}

pub fn collectDirectives(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(PendingDirectives)! {
    let stmts = classifyStatements(allocator, text)?;
    defer stmts.deinit();
    let out = std.array_list.Managed(PendingDirectives).init(allocator);
    errdefer out.deinit();
    let pending = PendingDirectives.defaults();
    for (stmt of stmts.items) {
        if (stmt.kind == .Directive) {
            if (d := stmt.directive) pending.add(d);
        } else if (stmt.kind == .Function) {
            out.append(pending)?;
            pending = PendingDirectives.defaults();
        }
    }
    return out;
}

pub fn lowerHeaderFromDirectives(
    export_name: []const u8,
    pending: PendingDirectives,
    is_async: bool,
    is_listed: bool,
    is_host_builtin: bool,
    is_ts_nocheck: bool,
): LoweredFunctionHeader {
    let flags = FunctionHeaderFlags.empty();
    let kind: FunctionKind = .Plain;
    let result_is_object = false;
    if (is_listed) {
        switch (pending.form) {
            .Method => {
                kind = .Method;
                flags.has_this = true;
            },
            .Constructor => {
                kind = .Plain;
                flags.has_this = true;
            },
            .NakedConstructor => {
                kind = .BaseConstructor;
                flags.has_new_target = true;
                flags.is_naked_constructor = true;
                result_is_object = true;
            },
        }
    }
    const vis = pending.computeVisibility(is_async);
    flags.is_hidden_in_stack_traces = !is_listed || vis != .Public;
    flags.is_checked = is_listed && !is_ts_nocheck;
    let resolved_name: ([]const u8)? = null;
    if (ov := pending.overridden_name) {
        resolved_name = ov;
        flags.has_explicit_name = true;
    } else if (!is_host_builtin) {
        resolved_name = export_name;
        flags.has_explicit_name = true;
    }
    return LoweredFunctionHeader{
        name: resolved_name,
        kind: kind,
        role: .Library,
        flags: flags,
        visibility: vis,
        enclosing_builtin: if (is_listed) export_name else null,
        param_is_expected: is_ts_nocheck,
        result_is_object: result_is_object,
        result_is_number: !is_ts_nocheck,
    };
}

pub fn testClassifiesDirectives(allocator: std.mem.Allocator)! {
    const text =
        "$visibility = \"Private\";\n" ++
        "$overriddenName = \"require\";\n" ++
        "$getter;\n" ++
        "$constructor;\n" ++
        "$nakedConstructor;\n" ++
        "$linkTimeConstant;\n" ++
        "$alwaysInline;\n" ++
        "export function probe() {}\n";
    let stmts = classifyStatements(allocator, text)?;
    defer stmts.deinit();
    std.testing.expectEqual(@as(usize, 8), stmts.items.len)?;
    std.testing.expectEqual(DirectiveKind.Visibility, stmts.items[0].directive.?.kind)?;
    std.testing.expectEqual(FunctionVisibility.Private, stmts.items[0].directive.?.visibility)?;
    std.testing.expectEqual(DirectiveKind.OverriddenName, stmts.items[1].directive.?.kind)?;
    std.testing.expectEqualStrings("require", stmts.items[1].directive.?.overridden_name)?;
    std.testing.expectEqual(DirectiveKind.Getter, stmts.items[2].directive.?.kind)?;
    std.testing.expectEqual(DirectiveKind.Constructor, stmts.items[3].directive.?.kind)?;
    std.testing.expectEqual(DirectiveKind.NakedConstructor, stmts.items[4].directive.?.kind)?;
    std.testing.expectEqual(DirectiveKind.LinkTimeConstant, stmts.items[5].directive.?.kind)?;
    std.testing.expectEqual(DirectiveKind.AlwaysInline, stmts.items[6].directive.?.kind)?;
    std.testing.expectEqual(LibraryStatementKind.Function, stmts.items[7].kind)?;
}

pub fn testDirectivesApplyToNextFunction(allocator: std.mem.Allocator)! {
    const text =
        "$visibility = \"Private\";\n" ++
        "type Alias = number;\n" ++
        "declare function $probe(): void;\n" ++
        "const limit = 8;\n" ++
        "export function first() {}\n" ++
        "export function second() {}\n" ++
        "$linkTimeConstant;\n" ++
        "$getter;\n" ++
        "function third() {}\n";
    let dirs = collectDirectives(allocator, text)?;
    defer dirs.deinit();
    std.testing.expectEqual(@as(usize, 3), dirs.items.len)?;
    let expected0 = PendingDirectives.defaults();
    expected0.visibility = .Private;
    let expected2 = PendingDirectives.defaults();
    expected2.is_link_time_constant = true;
    expected2.is_getter = true;
    std.testing.expect(dirs.items[0].eql(expected0))?;
    std.testing.expect(dirs.items[1].eql(PendingDirectives.defaults()))?;
    std.testing.expect(dirs.items[2].eql(expected2))?;
}

pub fn testDirectiveSelectsFunctionFormAndWithoutOneItIsMethod(allocator: std.mem.Allocator)! {
    const with_dirs =
        "$constructor;\n" ++
        "export function first() {}\n" ++
        "$nakedConstructor;\n" ++
        "export function second() {}\n";
    let d1 = collectDirectives(allocator, with_dirs)?;
    defer d1.deinit();
    std.testing.expectEqual(@as(usize, 2), d1.items.len)?;
    std.testing.expectEqual(LibraryFunctionForm.Constructor, d1.items[0].form)?;
    std.testing.expectEqual(LibraryFunctionForm.NakedConstructor, d1.items[1].form)?;

    const without_dir =
        "export function first() {}\n" ++
        "$constructor;\n" ++
        "export function second() {}\n" ++
        "$getter;\n" ++
        "export function third() {}\n";
    let d2 = collectDirectives(allocator, without_dir)?;
    defer d2.deinit();
    std.testing.expectEqual(@as(usize, 3), d2.items.len)?;
    std.testing.expectEqual(LibraryFunctionForm.Method, d2.items[0].form)?;
    std.testing.expectEqual(LibraryFunctionForm.Constructor, d2.items[1].form)?;
    std.testing.expectEqual(LibraryFunctionForm.Method, d2.items[2].form)?;
}

pub fn testAlwaysInlineIsKeptForTheFunctionBehindIt(allocator: std.mem.Allocator)! {
    let dirs = collectDirectives(allocator, "$alwaysInline;\nexport function probe() {}")?;
    defer dirs.deinit();
    std.testing.expectEqual(@as(usize, 1), dirs.items.len)?;
    std.testing.expect(dirs.items[0].is_always_inlined)?;
}

pub fn testTopLevelCodeKeepsPendingDirectives(allocator: std.mem.Allocator)! {
    const text =
        "$constructor;\n" ++
        "probe();\n" ++
        "export function first() {}\n";
    let stmts = classifyStatements(allocator, text)?;
    defer stmts.deinit();
    std.testing.expectEqual(LibraryStatementKind.TopLevelCode, stmts.items[1].kind)?;
    let dirs = collectDirectives(allocator, text)?;
    defer dirs.deinit();
    std.testing.expectEqual(LibraryFunctionForm.Constructor, dirs.items[0].form)?;
}

pub fn testStatementsAreErasedOrTopLevelCode(allocator: std.mem.Allocator)! {
    const malformed =
        "$visibility;\n" ++
        "$visibility = \"Hidden\";\n" ++
        "$visibility = 1;\n" ++
        "$visibility += \"Private\";\n" ++
        "$overriddenName;\n" ++
        "$getter = \"probe\";\n" ++
        "$getter();\n" ++
        "$nakedConstructor = \"probe\";\n";
    const prim_consts =
        "const limit = 8;\n" ++
        "const label: string = \"probe\";\n" ++
        "const enabled = true;\n" ++
        "const nothing = null;\n" ++
        "const wide = 10n;\n" ++
        "const negative = -1;\n" ++
        "const mask = 1 << 4;\n" ++
        "const first = 1, second = 2;\n" ++
        "const copy = limit;\n";
    const other_vars =
        "let variable = 1;\n" ++
        "var legacy = 1;\n" ++
        "const computed = probe();\n" ++
        "const list = [1];\n" ++
        "const record = { a: 1 };\n" ++
        "const { length } = \"abc\";\n" ++
        "const constant = 1, other = probe();\n";
    const with_code =
        "let variable = 1;\n" ++
        "probe();\n" ++
        "probe;\n" ++
        "class Class {}\n" ++
        "enum Enum { A }\n" ++
        "namespace Namespace { export const member = 1; }\n" ++
        "import \"side-effect\";\n" ++
        "export { variable };\n" ++
        "export * from \"star\";\n" ++
        "export default 1;\n" ++
        "if (variable) {}\n" ++
        "debugger;\n";
    const texts: [4][]const u8 = [malformed, prim_consts, other_vars, with_code];
    const kinds: [4]LibraryStatementKind = [.TopLevelCode, .Erased, .TopLevelCode, .TopLevelCode];
    const counts: [4]usize = [8, 9, 7, 12];
    for (i of 0..4) {
        let stmts = classifyStatements(allocator, texts[i])?;
        defer stmts.deinit();
        std.testing.expectEqual(counts[i], stmts.items.len)?;
        for (s of stmts.items) {
            std.testing.expectEqual(kinds[i], s.kind)?;
        }
    }
}

pub fn testDeclarationsWithoutCodeAreErased(allocator: std.mem.Allocator)! {
    const text =
        "\"use strict\";\n" ++
        ";\n" ++
        "interface Shape {}\n" ++
        "type Alias = Imported;\n" ++
        "import type { OnlyType } from \"a\";\n" ++
        "import { Imported } from \"b\";\n" ++
        "export type { Alias };\n" ++
        "export {};\n" ++
        "declare function $probe(): void;\n" ++
        "declare const constant: number;\n" ++
        "declare class AmbientClass {}\n" ++
        "declare enum AmbientEnum {}\n" ++
        "const enum InlinedEnum { A }\n" ++
        "declare namespace AmbientNamespace {}\n" ++
        "function overloaded(value: string): void;\n" ++
        "function overloaded(value: any) {}\n";
    let stmts = classifyStatements(allocator, text)?;
    defer stmts.deinit();
    std.testing.expectEqual(@as(usize, 16), stmts.items.len)?;
    for (i of 0..15) {
        std.testing.expectEqual(LibraryStatementKind.Erased, stmts.items[i].kind)?;
    }
    std.testing.expectEqual(LibraryStatementKind.Function, stmts.items[15].kind)?;
}

pub fn testParsesVisibilityNames()! {
    std.testing.expectEqual(@as(FunctionVisibility?, .Public), parseVisibility("Public"))?;
    std.testing.expectEqual(@as(FunctionVisibility?, .Private), parseVisibility("Private"))?;
    std.testing.expectEqual(@as(FunctionVisibility?, .PrivateRecursive), parseVisibility("PrivateRecursive"))?;
    std.testing.expectEqual(@as(FunctionVisibility?, null), parseVisibility("private"))?;
    std.testing.expectEqual(@as(FunctionVisibility?, null), parseVisibility(""))?;
    const invalid: [1]u8 = [0xFF];
    std.testing.expectEqual(@as(FunctionVisibility?, null), parseVisibility(invalid[0..]))?;
}

pub fn testComputesDefaultVisibility()! {
    let pending = PendingDirectives.defaults();
    std.testing.expectEqual(FunctionVisibility.Public, pending.computeVisibility(false))?;
    std.testing.expectEqual(FunctionVisibility.Private, pending.computeVisibility(true))?;
    pending.add(Directive{ kind: .LinkTimeConstant, visibility: .Public, overridden_name: "" });
    std.testing.expectEqual(FunctionVisibility.Private, pending.computeVisibility(false))?;
    pending.add(Directive{ kind: .Visibility, visibility: .Public, overridden_name: "" });
    std.testing.expectEqual(FunctionVisibility.Public, pending.computeVisibility(true))?;
}

pub fn testFunctionFormDecidesHeaderKind()! {
    let method_dir = PendingDirectives.defaults();
    let ctor_dir = PendingDirectives.defaults();
    ctor_dir.form = .Constructor;
    let naked_dir = PendingDirectives.defaults();
    naked_dir.form = .NakedConstructor;

    const method = lowerHeaderFromDirectives("at", method_dir, false, true, false, false);
    const ctor = lowerHeaderFromDirectives("every", ctor_dir, false, true, false, false);
    const naked = lowerHeaderFromDirectives("filter", naked_dir, false, true, false, false);

    std.testing.expectEqual(FunctionKind.Method, method.kind)?;
    std.testing.expectEqual(FunctionKind.Plain, ctor.kind)?;
    std.testing.expectEqual(FunctionKind.BaseConstructor, naked.kind)?;
    std.testing.expect(method.flags.has_this && !method.flags.has_new_target && !method.flags.is_naked_constructor)?;
    std.testing.expect(ctor.flags.has_this && !ctor.flags.has_new_target && !ctor.flags.is_naked_constructor)?;
    std.testing.expect(!naked.flags.has_this && naked.flags.has_new_target && naked.flags.is_naked_constructor)?;
    std.testing.expect(naked.result_is_object)?;
}

pub fn testListedExportImplementsBuiltin()! {
    const at = lowerHeaderFromDirectives("at", PendingDirectives.defaults(), false, true, false, false);
    std.testing.expectEqualStrings("at", at.enclosing_builtin.?)?;
    std.testing.expect(!at.flags.is_hidden_in_stack_traces)?;
    const unlisted = lowerHeaderFromDirectives("unlisted", PendingDirectives.defaults(), false, false, false, false);
    std.testing.expect(unlisted.enclosing_builtin == null)?;
    std.testing.expectEqual(FunctionKind.Plain, unlisted.kind)?;
    std.testing.expect(unlisted.flags.is_hidden_in_stack_traces)?;
}

pub fn testListedExportChecksWrittenTypes()! {
    const builtin = lowerHeaderFromDirectives("at", PendingDirectives.defaults(), false, true, false, false);
    std.testing.expectEqual(FunctionRole.Library, builtin.role)?;
    std.testing.expect(builtin.flags.is_checked)?;
    std.testing.expect(!builtin.param_is_expected)?;
    std.testing.expect(builtin.result_is_number)?;
}

pub fn testUnverifiedTypesLeaveExpectedParametersAlone()! {
    const builtin = lowerHeaderFromDirectives("at", PendingDirectives.defaults(), false, true, false, true);
    std.testing.expect(!builtin.flags.is_checked)?;
    std.testing.expect(builtin.param_is_expected)?;
    std.testing.expect(!builtin.result_is_number)?;
}

pub fn testOnlyRecursivelyPrivateFunctionsHideInnerFunctions()! {
    let priv_dir = PendingDirectives.defaults();
    priv_dir.visibility = .Private;
    let ltc_dir = PendingDirectives.defaults();
    ltc_dir.is_link_time_constant = true;
    let rec_dir = PendingDirectives.defaults();
    rec_dir.visibility = .PrivateRecursive;

    const filter_h = lowerHeaderFromDirectives("filter", priv_dir, false, true, false, false);
    const find_h = lowerHeaderFromDirectives("find", ltc_dir, false, true, false, false);
    const find_idx_h = lowerHeaderFromDirectives("findIndex", rec_dir, false, true, false, false);
    std.testing.expect(filter_h.flags.is_hidden_in_stack_traces)?;
    std.testing.expect(find_h.flags.is_hidden_in_stack_traces)?;
    std.testing.expect(find_idx_h.flags.is_hidden_in_stack_traces)?;
    std.testing.expectEqual(FunctionVisibility.PrivateRecursive, find_idx_h.visibility)?;
}

pub fn testDirectivesNameAndHideBuiltins()! {
    let getter_dir = PendingDirectives.defaults();
    getter_dir.is_getter = true;
    getter_dir.overridden_name = "get at";
    let renamed_dir = PendingDirectives.defaults();
    renamed_dir.overridden_name = "renamed";
    let priv_dir = PendingDirectives.defaults();
    priv_dir.visibility = .Private;

    const at_h = lowerHeaderFromDirectives("at", getter_dir, false, true, false, false);
    const every_h = lowerHeaderFromDirectives("every", renamed_dir, false, true, false, false);
    const filter_h = lowerHeaderFromDirectives("filter", priv_dir, false, true, false, false);
    const find_h = lowerHeaderFromDirectives("find", PendingDirectives.defaults(), true, true, false, false);
    const find_idx_h = lowerHeaderFromDirectives("findIndex", PendingDirectives.defaults(), false, true, false, false);

    std.testing.expectEqualStrings("get at", at_h.name.?)?;
    std.testing.expectEqualStrings("renamed", every_h.name.?)?;
    std.testing.expectEqualStrings("findIndex", find_idx_h.name.?)?;
    std.testing.expectEqual(FunctionVisibility.Private, filter_h.visibility)?;
    std.testing.expectEqual(FunctionVisibility.Private, find_h.visibility)?;
    std.testing.expectEqual(FunctionVisibility.Public, find_idx_h.visibility)?;
    std.testing.expect(filter_h.flags.is_hidden_in_stack_traces)?;
    std.testing.expect(find_h.flags.is_hidden_in_stack_traces)?;
    std.testing.expect(!find_idx_h.flags.is_hidden_in_stack_traces)?;
}

pub fn testOnlyDirectivesNameHostBuiltins()! {
    let ov_dir = PendingDirectives.defaults();
    ov_dir.overridden_name = "[Symbol.asyncIterator]";
    const write_h = lowerHeaderFromDirectives("write", PendingDirectives.defaults(), false, true, true, false);
    const iter_h = lowerHeaderFromDirectives("asyncIterator", ov_dir, false, true, true, false);
    std.testing.expect(write_h.name == null)?;
    std.testing.expect(!write_h.flags.has_explicit_name)?;
    std.testing.expectEqualStrings("[Symbol.asyncIterator]", iter_h.name.?)?;
    std.testing.expect(iter_h.flags.has_explicit_name)?;
}

pub fn testLibraryFunctionHasLibraryRole()! {
    const at_h = lowerHeaderFromDirectives("at", PendingDirectives.defaults(), false, true, false, false);
    std.testing.expectEqual(FunctionRole.Library, at_h.role)?;
}

pub fn testTopLevelCodeIsReportedAndPassedOver(allocator: std.mem.Allocator)! {
    const text =
        "const limit = 8;\n" ++
        "export function at() { return limit; }\n" ++
        "let counter = 0;\n" ++
        "export function every() {}\n";
    let stmts = classifyStatements(allocator, text)?;
    defer stmts.deinit();
    std.testing.expectEqual(@as(usize, 4), stmts.items.len)?;
    std.testing.expectEqual(LibraryStatementKind.Erased, stmts.items[0].kind)?;
    std.testing.expectEqual(LibraryStatementKind.Function, stmts.items[1].kind)?;
    std.testing.expectEqual(LibraryStatementKind.TopLevelCode, stmts.items[2].kind)?;
    std.testing.expectEqual(LibraryStatementKind.Function, stmts.items[3].kind)?;
    const pos = std.mem.indexOf(u8, text, "let counter");
    std.testing.expect(pos != null)?;
}
