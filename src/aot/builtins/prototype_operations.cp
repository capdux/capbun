// Source: bun-v1.5.0 src/aot/builtins/prototype_operations.rs | Eco: standalone

import table from "./table.cp";

pub const BuiltinId = table.BuiltinId;

pub struct SetPrototypeOp { object: u8, parent: u8 }
pub struct CreateObjectOp { parent: u8 }
pub struct LinkClassesOp { target_child: u8, parent: u8 }
pub struct CopyPropertiesOp { target: u8 }
pub struct DefinePropertyOp { object: u8, key: u8, descriptor: u8 }
pub struct DefinePropertiesOp { object: u8, descriptors: u8 }
pub struct CallFunctionOp { receiver: u8 }

pub union(enum) PrototypeOperation {
    SetPrototype: SetPrototypeOp,
    CreateObject: CreateObjectOp,
    LinkClasses: LinkClassesOp,
    CopyProperties: CopyPropertiesOp,
    DefineProperty: DefinePropertyOp,
    DefineProperties: DefinePropertiesOp,
    CallFunction: CallFunctionOp,
}

pub union(enum) NamedValue {
    Class: u32,
    Function: u32,
    PrototypeOperation: PrototypeOperation,
}

pub union(enum) StaticReferent {
    Class: u32,
    Function: u32,
    Builtin: BuiltinId,
    Namespace: u32,
    Unknown: u32,
}

pub fn prototype_operation_of(builtin: BuiltinId): PrototypeOperation? {
    return switch (table.canonical_id(builtin)) {
        .ObjectSetPrototypeOf, .ReflectSetPrototypeOf => PrototypeOperation{ SetPrototype: SetPrototypeOp{ object: 0, parent: 1 } },
        .ObjectCreate => PrototypeOperation{ CreateObject: CreateObjectOp{ parent: 0 } },
        .NodeUtilInherits => PrototypeOperation{ LinkClasses: LinkClassesOp{ target_child: 0, parent: 1 } },
        .PrivateGlobalsToClass => PrototypeOperation{ LinkClasses: LinkClassesOp{ target_child: 0, parent: 2 } },
        .ObjectAssign => PrototypeOperation{ CopyProperties: CopyPropertiesOp{ target: 0 } },
        .ObjectDefineProperty, .ReflectDefineProperty => PrototypeOperation{ DefineProperty: DefinePropertyOp{ object: 0, key: 1, descriptor: 2 } },
        .ObjectDefineProperties => PrototypeOperation{ DefineProperties: DefinePropertiesOp{ object: 0, descriptors: 1 } },
        .FunctionPrototypeCall, .FunctionPrototypeApply => PrototypeOperation{ CallFunction: CallFunctionOp{ receiver: 0 } },
        else => null,
    };
}

pub fn named_value_of(referent: StaticReferent): NamedValue? {
    return switch (referent) {
        .Class cls => NamedValue{ Class: cls },
        .Function func => NamedValue{ Function: func },
        .Builtin builtin => {
            if (op := prototype_operation_of(builtin)) return NamedValue{ PrototypeOperation: op };
            return null;
        },
        .Namespace, .Unknown => null,
    };
}
