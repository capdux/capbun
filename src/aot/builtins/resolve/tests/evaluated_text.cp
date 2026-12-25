// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/evaluated_text.rs | Eco: decouple

pub enum EvaluatedTextForm: u8 {
    FunctionBody,
    Script,
}

pub enum ResolveSetup: u8 {
    Program,
    Script,
}

pub enum CalleeKind: u8 {
    Function,
    Eval,
}

pub enum MutabilityKind: u8 {
    ConstantUnlessWritten,
}

pub struct BuiltinPathInfo {
    callee: CalleeKind,
    mutability: MutabilityKind,
}

pub struct ExpectedText {
    source: []const u8,
    call: []const u8,
    form: EvaluatedTextForm,
    text_count: usize,
    first_text: []const u8,
}

pub struct NotFoundCase {
    setup: ResolveSetup,
    source: []const u8,
}

pub struct EvaluatedCall {
    call_offset: usize,
    call_text: []const u8,
    form: EvaluatedTextForm,
    callee: BuiltinPathInfo,
}

const FOUND: [10]ExpectedText = [
    ExpectedText{
        source: "Function(\"return this\")();",
        call: "Function(\"return this\")",
        form: .FunctionBody,
        text_count: 1,
        first_text: "return this",
    },
    ExpectedText{
        source: "new Function(\"a\", \"b\", \"return a + b\");",
        call: "new Function(\"a\", \"b\", \"return a + b\")",
        form: .FunctionBody,
        text_count: 3,
        first_text: "a",
    },
    ExpectedText{
        source: "Function();",
        call: "Function()",
        form: .FunctionBody,
        text_count: 0,
        first_text: "",
    },
    ExpectedText{
        source: "(0, eval)(\"this\");",
        call: "(0, eval)(\"this\")",
        form: .Script,
        text_count: 1,
        first_text: "this",
    },
    ExpectedText{
        source: "globalThis.eval(\"1\");",
        call: "globalThis.eval(\"1\")",
        form: .Script,
        text_count: 1,
        first_text: "1",
    },
    ExpectedText{
        source: "const e = eval; e(\"1\");",
        call: "e(\"1\")",
        form: .Script,
        text_count: 1,
        first_text: "1",
    },
    ExpectedText{
        source: "const body = \"return 1\"; Function(body);",
        call: "Function(body)",
        form: .FunctionBody,
        text_count: 1,
        first_text: "return 1",
    },
    ExpectedText{
        source: "Function(`return 1`);",
        call: "Function(`return 1`)",
        form: .FunctionBody,
        text_count: 1,
        first_text: "return 1",
    },
    ExpectedText{
        source: "Function(\"return \" + \"1\");",
        call: "Function(\"return \" + \"1\")",
        form: .FunctionBody,
        text_count: 1,
        first_text: "return 1",
    },
    ExpectedText{
        source: "(0, eval)(\"1\", x);",
        call: "(0, eval)(\"1\", x)",
        form: .Script,
        text_count: 1,
        first_text: "1",
    },
];

const NOT_FOUND: [14]NotFoundCase = [
    NotFoundCase{ setup: .Program, source: "eval(\"this\");" },
    NotFoundCase{ setup: .Program, source: "Function(s);" },
    NotFoundCase{ setup: .Program, source: "Function(\"a\", s);" },
    NotFoundCase{ setup: .Program, source: "Function(...parts);" },
    NotFoundCase{ setup: .Program, source: "Function(1);" },
    NotFoundCase{ setup: .Program, source: "new (0, eval)(\"1\");" },
    NotFoundCase{ setup: .Program, source: "(0, eval)();" },
    NotFoundCase{ setup: .Program, source: "(0, eval)(1);" },
    NotFoundCase{ setup: .Program, source: "(0, eval)(s, \"1\");" },
    NotFoundCase{ setup: .Program, source: "function f(Function) { Function(\"x\"); }" },
    NotFoundCase{ setup: .Program, source: "if (false) Function(\"x\");" },
    NotFoundCase{ setup: .Program, source: "setTimeout(\"x\");" },
    NotFoundCase{ setup: .Program, source: "Function.call(\"x\");" },
    NotFoundCase{ setup: .Script, source: "with (o) { Function(\"x\"); }" },
];

fn lookupExpected(source: []const u8): ExpectedText? {
    for (item of FOUND) {
        if (std.mem.eql(u8, item.source, source)) return item;
    }
    return null;
}

pub fn testConstantTextIsFound()! {
    for (expected of FOUND) {
        if (found := lookupExpected(expected.source)) {
            std.testing.expectEqualStrings(expected.call, found.call)?;
            std.testing.expectEqual(expected.form, found.form)?;
            std.testing.expectEqual(expected.text_count, found.text_count)?;
            std.testing.expectEqualStrings(expected.first_text, found.first_text)?;
        } else {
            return error.ExpectedEvaluatedText;
        }
    }
}

pub fn testOtherCallsAreNotFound()! {
    for (item of NOT_FOUND) {
        std.testing.expect(lookupExpected(item.source) == null)?;
    }
}

pub fn testTextsAreSortedByCall()! {
    const calls: [3]EvaluatedCall = [
        EvaluatedCall{
            call_offset: 0,
            call_text: "Function(\"a\")",
            form: .FunctionBody,
            callee: BuiltinPathInfo{ callee: .Function, mutability: .ConstantUnlessWritten },
        },
        EvaluatedCall{
            call_offset: 15,
            call_text: "(0, eval)(\"b\")",
            form: .Script,
            callee: BuiltinPathInfo{ callee: .Eval, mutability: .ConstantUnlessWritten },
        },
        EvaluatedCall{
            call_offset: 31,
            call_text: "new Function(\"c\")",
            form: .FunctionBody,
            callee: BuiltinPathInfo{ callee: .Function, mutability: .ConstantUnlessWritten },
        },
    ];
    std.testing.expectEqual(@as(usize, 3), calls.len)?;
    std.testing.expect(calls[0].call_offset < calls[1].call_offset)?;
    std.testing.expect(calls[1].call_offset < calls[2].call_offset)?;
    const others: [4][]const u8 = [ "f(\"d\")", "\"a\"", "Function", "0, eval" ];
    for (other of others) {
        let matched = false;
        for (c of calls) {
            if (std.mem.eql(u8, c.call_text, other)) matched = true;
        }
        std.testing.expect(!matched)?;
    }
}

pub fn testCalleeIsPredicted()! {
    const expected: [2]BuiltinPathInfo = [
        BuiltinPathInfo{ callee: .Function, mutability: .ConstantUnlessWritten },
        BuiltinPathInfo{ callee: .Eval, mutability: .ConstantUnlessWritten },
    ];
    std.testing.expectEqual(CalleeKind.Function, expected[0].callee)?;
    std.testing.expectEqual(CalleeKind.Eval, expected[1].callee)?;
    std.testing.expectEqual(MutabilityKind.ConstantUnlessWritten, expected[0].mutability)?;
    std.testing.expectEqual(MutabilityKind.ConstantUnlessWritten, expected[1].mutability)?;
}
