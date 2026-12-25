// Source: bun-v1.5.0 src/aot/builtins/prototype_operations/tests.rs | Eco: decouple

pub const BuiltinId = enum(u8) {
    object_set_prototype_of,
    reflect_set_prototype_of,
    object_create,
    node_util_inherits,
    private_globals_to_class,
    object_assign,
    object_define_property,
    reflect_define_property,
    object_define_properties,
    function_prototype_call,
    function_prototype_apply,
    object,
    object_prototype,
    object_keys,
    reflect_get,
    function_prototype_to_string,
    private_globals_inherits,
    node_util,
};

pub struct ClassRef { file: u32, cls: u32 }
pub struct FunctionRef { file: u32, func: u32 }

pub const OpKind = enum(u8) {
    set_prototype,
    create_object,
    link_classes,
    copy_properties,
    define_property,
    define_properties,
    call_function,
};

pub struct PrototypeOperation {
    kind: OpKind,
    arg0: u8,
    arg1: u8,
    arg2: u8,
}

pub union(enum) StaticReferent {
    cls: ClassRef,
    func: FunctionRef,
    builtin: BuiltinId,
    namespace_module: void,
    unknown_free_name: void,
}

pub union(enum) NamedValue {
    cls: ClassRef,
    func: FunctionRef,
    prototype_operation: PrototypeOperation,
}

fn prototypeOperationOf(builtin: BuiltinId): PrototypeOperation? {
    return switch (builtin) {
        .object_set_prototype_of, .reflect_set_prototype_of => PrototypeOperation{ kind: .set_prototype, arg0: 0, arg1: 1, arg2: 0 },
        .object_create => PrototypeOperation{ kind: .create_object, arg0: 0, arg1: 0, arg2: 0 },
        .node_util_inherits => PrototypeOperation{ kind: .link_classes, arg0: 0, arg1: 1, arg2: 0 },
        .private_globals_to_class => PrototypeOperation{ kind: .link_classes, arg0: 0, arg1: 2, arg2: 0 },
        .object_assign => PrototypeOperation{ kind: .copy_properties, arg0: 0, arg1: 0, arg2: 0 },
        .object_define_property, .reflect_define_property => PrototypeOperation{ kind: .define_property, arg0: 0, arg1: 1, arg2: 2 },
        .object_define_properties => PrototypeOperation{ kind: .define_properties, arg0: 0, arg1: 1, arg2: 0 },
        .function_prototype_call, .function_prototype_apply => PrototypeOperation{ kind: .call_function, arg0: 0, arg1: 0, arg2: 0 },
        else => null,
    };
}

fn namedValueOf(referent: StaticReferent): NamedValue? {
    return switch (referent) {
        .cls c => NamedValue{ cls: c },
        .func f => NamedValue{ func: f },
        .builtin b => if (op := prototypeOperationOf(b)) NamedValue{ prototype_operation: op } else null,
        .namespace_module, .unknown_free_name => null,
    };
}

pub struct OpCase {
    builtin: BuiltinId,
    expected: PrototypeOperation,
}

pub fn testOperandsArePositionsOfArguments()! {
    const set_proto = PrototypeOperation{ kind: .set_prototype, arg0: 0, arg1: 1, arg2: 0 };
    const call_fn = PrototypeOperation{ kind: .call_function, arg0: 0, arg1: 0, arg2: 0 };
    const def_prop = PrototypeOperation{ kind: .define_property, arg0: 0, arg1: 1, arg2: 2 };
    const cases: [11]OpCase = [
        OpCase{ builtin: .object_set_prototype_of, expected: set_proto },
        OpCase{ builtin: .reflect_set_prototype_of, expected: set_proto },
        OpCase{ builtin: .object_create, expected: PrototypeOperation{ kind: .create_object, arg0: 0, arg1: 0, arg2: 0 } },
        OpCase{ builtin: .node_util_inherits, expected: PrototypeOperation{ kind: .link_classes, arg0: 0, arg1: 1, arg2: 0 } },
        OpCase{ builtin: .private_globals_to_class, expected: PrototypeOperation{ kind: .link_classes, arg0: 0, arg1: 2, arg2: 0 } },
        OpCase{ builtin: .object_assign, expected: PrototypeOperation{ kind: .copy_properties, arg0: 0, arg1: 0, arg2: 0 } },
        OpCase{ builtin: .object_define_property, expected: def_prop },
        OpCase{ builtin: .reflect_define_property, expected: def_prop },
        OpCase{ builtin: .object_define_properties, expected: PrototypeOperation{ kind: .define_properties, arg0: 0, arg1: 1, arg2: 0 } },
        OpCase{ builtin: .function_prototype_call, expected: call_fn },
        OpCase{ builtin: .function_prototype_apply, expected: call_fn },
    ];
    for (c of cases) {
        std.testing.expectEqual(@as(PrototypeOperation?, c.expected), prototypeOperationOf(c.builtin))?;
    }
}

pub fn testOtherBuiltinsAndNamedValues()! {
    const others: [7]BuiltinId = [
        .object, .object_prototype, .object_keys, .reflect_get,
        .function_prototype_to_string, .private_globals_inherits, .node_util,
    ];
    for (b of others) {
        std.testing.expect(prototypeOperationOf(b) == null)?;
    }
    const cls_ref = ClassRef{ file: 1, cls: 2 };
    const fn_ref = FunctionRef{ file: 3, func: 4 };
    std.testing.expect(namedValueOf(StaticReferent{ cls: cls_ref }) != null)?;
    std.testing.expect(namedValueOf(StaticReferent{ func: fn_ref }) != null)?;
    std.testing.expect(namedValueOf(StaticReferent{ builtin: .object_create }) != null)?;
    std.testing.expect(namedValueOf(StaticReferent{ builtin: .object_keys }) == null)?;
    std.testing.expect(namedValueOf(StaticReferent{ namespace_module: undefined }) == null)?;
    std.testing.expect(namedValueOf(StaticReferent{ unknown_free_name: undefined }) == null)?;
}
