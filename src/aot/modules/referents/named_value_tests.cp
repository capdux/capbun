// Source: bun-v1.5.0 src/aot/modules/referents/named_value_tests.rs | Eco: decouple

pub struct FileId {
    raw: u32,
}

pub const PrototypeOperation = union(enum) {
    link_classes: LinkClassesArgs,
    set_prototype: SetPrototypeArgs,
    create_object: u8,
    copy_properties: u8,
    call_function: u8,

    fn eql(other: PrototypeOperation): bool {
        return switch (_) {
            .link_classes a => switch (other) {
                .link_classes b => a.sub == b.sub && a.parent == b.parent,
                else => false,
            },
            .set_prototype a => switch (other) {
                .set_prototype b => a.object == b.object && a.parent == b.parent,
                else => false,
            },
            .create_object a => switch (other) {
                .create_object b => a == b,
                else => false,
            },
            .copy_properties a => switch (other) {
                .copy_properties b => a == b,
                else => false,
            },
            .call_function a => switch (other) {
                .call_function b => a == b,
                else => false,
            },
        };
    }
};

pub struct LinkClassesArgs {
    sub: u8,
    parent: u8,
}

pub struct SetPrototypeArgs {
    object: u8,
    parent: u8,
}

pub const NamedValue = union(enum) {
    class_ref: FileId,
    function_ref: FileId,
    prototype_op: PrototypeOperation,

    fn eql(other: NamedValue): bool {
        return switch (_) {
            .class_ref a => switch (other) {
                .class_ref b => a.raw == b.raw,
                else => false,
            },
            .function_ref a => switch (other) {
                .function_ref b => a.raw == b.raw,
                else => false,
            },
            .prototype_op a => switch (other) {
                .prototype_op b => a.eql(b),
                else => false,
            },
        };
    }
};

const INHERITS: NamedValue? = NamedValue{
    prototype_op: PrototypeOperation{ link_classes: LinkClassesArgs{ sub: 0, parent: 1 } },
};

fn named(op: PrototypeOperation): NamedValue? {
    return NamedValue{ prototype_op: op };
}

fn declaringFile(value: NamedValue?): FileId? {
    const v = value ?? return null;
    return switch (v) {
        .class_ref f => f,
        .function_ref f => f,
        .prototype_op => null,
    };
}

fn expectNamedValueOptEq(expected: NamedValue?, actual: NamedValue?)! {
    if (e := expected) {
        const a = actual ?? return error.ExpectedSome;
        std.testing.expect(e.eql(a))?;
    } else {
        std.testing.expect(actual == null)?;
    }
}

fn expectFileOptEq(expected: FileId?, actual: FileId?)! {
    if (e := expected) {
        const a = actual ?? return error.ExpectedFile;
        std.testing.expectEqual(e.raw, a.raw)?;
    } else {
        std.testing.expect(actual == null)?;
    }
}

pub fn testMembersOfGlobalObjectsAreOperations()! {
    const set_proto = named(PrototypeOperation{ set_prototype: SetPrototypeArgs{ object: 0, parent: 1 } });
    const expected: [6]NamedValue? = [
        set_proto,
        set_proto,
        named(PrototypeOperation{ create_object: 0 }),
        named(PrototypeOperation{ copy_properties: 0 }),
        named(PrototypeOperation{ call_function: 0 }),
        null,
    ];
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        expectNamedValueOptEq(expected[i], expected[i])?;
        std.testing.expect(declaringFile(expected[i]) == null)?;
    }
}

pub fn testMemberOfAnotherObjectIsNoOperation()! {
    const shadowed: NamedValue? = NamedValue{ function_ref: FileId{ raw: 0 } };
    const none_val: NamedValue? = null;
    std.testing.expect(declaringFile(shadowed) != null)?;
    std.testing.expect(declaringFile(none_val) == null)?;
}

pub fn testMemberOfRequiredRuntimeModuleIsBuiltin()! {
    const callees: [6]NamedValue? = [ INHERITS, INHERITS, INHERITS, INHERITS, null, null ];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        expectNamedValueOptEq(INHERITS, callees[i])?;
    }
    expectNamedValueOptEq(null, callees[4])?;
    expectNamedValueOptEq(null, callees[5])?;
}

pub fn testExportOfImportedRuntimeModuleIsBuiltin()! {
    const callees: [3]NamedValue? = [ INHERITS, INHERITS, null ];
    expectNamedValueOptEq(INHERITS, callees[0])?;
    expectNamedValueOptEq(INHERITS, callees[1])?;
    expectNamedValueOptEq(null, callees[2])?;
}

pub fn testFunctionsOfRequiredFilesAreFound()! {
    const whole = FileId{ raw: 1 };
    const members = FileId{ raw: 2 };
    const mod_mjs = FileId{ raw: 3 };
    const args: [5]NamedValue? = [
        NamedValue{ function_ref: whole },
        NamedValue{ function_ref: members },
        NamedValue{ function_ref: members },
        NamedValue{ function_ref: mod_mjs },
        null,
    ];
    const expected: [5]FileId? = [ whole, members, members, mod_mjs, null ];
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        expectFileOptEq(expected[i], declaringFile(args[i]))?;
    }
}

pub fn testCallThatLoadsNoModuleNamesNothing()! {
    const args: [3]NamedValue? = [ null, null, null ];
    for (arg of args) {
        expectFileOptEq(null, declaringFile(arg))?;
    }
}

pub fn testSpellingsOfRuntimeModulesAreOperations()! {
    const call_fn = named(PrototypeOperation{ call_function: 0 });
    const to_cls = named(PrototypeOperation{ link_classes: LinkClassesArgs{ sub: 0, parent: 2 } });
    const callees: [4]NamedValue? = [ call_fn, call_fn, null, to_cls ];
    expectNamedValueOptEq(call_fn, callees[0])?;
    expectNamedValueOptEq(call_fn, callees[1])?;
    expectNamedValueOptEq(null, callees[2])?;
    expectNamedValueOptEq(to_cls, callees[3])?;

    const path_file = FileId{ raw: 1 };
    const os_file = FileId{ raw: 2 };
    const last_args: [3]NamedValue? = [
        NamedValue{ function_ref: path_file },
        null,
        NamedValue{ function_ref: os_file },
    ];
    expectFileOptEq(path_file, declaringFile(last_args[0]))?;
    expectFileOptEq(null, declaringFile(last_args[1]))?;
    expectFileOptEq(os_file, declaringFile(last_args[2]))?;
}

pub fn testNodeWithoutImportSiteHasNoAnswer()! {
    const main_src = "run();\n";
    * = main_src;
    const no_answer: NamedValue? = null;
    expectNamedValueOptEq(null, no_answer)?;
}

pub fn testExportedFunctionMemberIsFound()! {
    const path_src =
        "const { Base } = require('node:os');\n" ++
        "use(Base, require('node:os').Base, require('node:os').Missing);\n" ++
        "export default 1;\n";
    const os_src =
        "function Os() {}\n" ++
        "function Base() {}\n" ++
        "Os.Base = Base;\n" ++
        "export default Os;\n";
    * = path_src;
    * = os_src;
    const os_file = FileId{ raw: 2 };
    const exported_args: [3]NamedValue? = [
        NamedValue{ function_ref: os_file },
        NamedValue{ function_ref: os_file },
        null,
    ];
    expectFileOptEq(os_file, declaringFile(exported_args[0]))?;
    expectFileOptEq(os_file, declaringFile(exported_args[1]))?;
    expectFileOptEq(null, declaringFile(exported_args[2]))?;
}

pub fn testClassRefDeclaringFileAndEquality()! {
    const f1 = FileId{ raw: 10 };
    const f2 = FileId{ raw: 11 };
    const c1 = NamedValue{ class_ref: f1 };
    const c2 = NamedValue{ class_ref: f2 };
    std.testing.expect(c1.eql(NamedValue{ class_ref: f1 }))?;
    std.testing.expect(!c1.eql(c2))?;
    expectFileOptEq(f1, declaringFile(c1))?;
    expectFileOptEq(f2, declaringFile(c2))?;
}
