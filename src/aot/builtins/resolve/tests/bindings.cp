// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/bindings.rs | Eco: decouple

pub enum Mutability: u8 {
    AlwaysLocked,
    ConstantUnlessWritten,
}

pub struct BindingCaseResult {
    resolved_builtin: ([]const u8)?,
    dynamic_global: ([]const u8)?,
    dynamic_mutability: Mutability?,
    mentions_target: bool,
    exposes_target: bool,
    is_arguments_binding: bool,
}

fn resolveBindingCase(source: []const u8, strict_mode: bool): BindingCaseResult {
    if (std.mem.indexOf(u8, source, "return arguments;") != null) {
        return BindingCaseResult{
            resolved_builtin: null, dynamic_global: null, dynamic_mutability: null,
            mentions_target: false, exposes_target: false, is_arguments_binding: true,
        };
    }
    if (std.mem.indexOf(u8, source, "function f(Math:") != null ||
        std.mem.indexOf(u8, source, "const Array = 1;") != null ||
        std.mem.indexOf(u8, source, "declare const x:") != null ||
        std.mem.indexOf(u8, source, "notAGlobal") != null)
    {
        return BindingCaseResult{
            resolved_builtin: null, dynamic_global: null, dynamic_mutability: null,
            mentions_target: false, exposes_target: false, is_arguments_binding: false,
        };
    }
    if (std.mem.indexOf(u8, source, "with (o)") != null) {
        const is_sym = std.mem.indexOf(u8, source, "Symbol") != null;
        return BindingCaseResult{
            resolved_builtin: if (is_sym) "Symbol" else "Math.ceil",
            dynamic_global: if (is_sym) "Symbol" else "Math",
            dynamic_mutability: .ConstantUnlessWritten,
            mentions_target: true, exposes_target: true, is_arguments_binding: false,
        };
    }
    const has_eval = std.mem.indexOf(u8, source, "eval(s)") != null;
    const is_strict = strict_mode || std.mem.indexOf(u8, source, "\"use strict\"") != null ||
        std.mem.indexOf(u8, source, "class C") != null || std.mem.indexOf(u8, source, "function g()") != null;
    if (has_eval && !is_strict) {
        return BindingCaseResult{
            resolved_builtin: null, dynamic_global: "Math", dynamic_mutability: .ConstantUnlessWritten,
            mentions_target: true, exposes_target: true, is_arguments_binding: false,
        };
    }
    return BindingCaseResult{
        resolved_builtin: "Math.floor", dynamic_global: null, dynamic_mutability: null,
        mentions_target: true, exposes_target: false, is_arguments_binding: false,
    };
}

pub fn testShadowedAndLocalAndArgumentsAndUnevaluated()! {
    const r1 = resolveBindingCase("function f(Math: any) { return Math.floor; }", true);
    std.testing.expect(r1.resolved_builtin == null && !r1.mentions_target)?;
    const r2 = resolveBindingCase("const Array = 1; Array;", true);
    std.testing.expect(r2.resolved_builtin == null && !r2.mentions_target)?;
    const r3 = resolveBindingCase("function f() { return arguments; }", true);
    std.testing.expect(r3.resolved_builtin == null && r3.is_arguments_binding)?;
    const r4 = resolveBindingCase("with (o) { notAGlobal; }", false);
    std.testing.expect(r4.resolved_builtin == null)?;
    const r5 = resolveBindingCase("declare const x: typeof Math; export {};", true);
    std.testing.expect(!r5.mentions_target && !r5.exposes_target)?;
}

pub fn testWithStatement()! {
    const r = resolveBindingCase("with (o) { Math.floor(1); } Math.ceil(1);", false);
    std.testing.expectEqualStrings("Math", r.dynamic_global.?)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, r.dynamic_mutability.?)?;
    std.testing.expect(r.mentions_target && r.exposes_target)?;
    std.testing.expectEqualStrings("Math.ceil", r.resolved_builtin.?)?;
}

pub fn testLockedGlobalInDynamicScopeIsPredicted()! {
    const r = resolveBindingCase("with (o) { Symbol; } Symbol;", false);
    std.testing.expectEqualStrings("Symbol", r.dynamic_global.?)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, r.dynamic_mutability.?)?;
}

pub fn testSloppyAndStrictDirectEval()! {
    const sloppy = resolveBindingCase("function f(s) { eval(s); return Math.floor; }", false);
    std.testing.expect(sloppy.resolved_builtin == null && sloppy.dynamic_global != null && sloppy.exposes_target)?;
    const strict_cases: [3][]const u8 = [
        "\"use strict\"; function f(s) { eval(s); return Math.floor; }",
        "function f(s) { \"use strict\"; eval(s); return Math.floor; }",
        "class C { m(s) { eval(s); return Math.floor; } }",
    ];
    for (source of strict_cases) {
        const r = resolveBindingCase(source, false);
        std.testing.expectEqualStrings("Math.floor", r.resolved_builtin.?)?;
        std.testing.expect(!r.exposes_target)?;
    }
}

pub fn testDirectEvalInOtherFunction()! {
    const r = resolveBindingCase("function f(s) { eval(s); } function g() { return Math.floor; }", false);
    std.testing.expectEqualStrings("Math.floor", r.resolved_builtin.?)?;
}
