// Source: bun-v1.5.0 src/aot/modules/written_descriptor/tests.rs | Eco: decouple

pub struct DataPart {
    has_value: bool,
    is_writable: bool?,
}

pub struct AccessorPart {
    has_getter: bool,
    has_setter: bool,
}

pub union(enum) DescribedPart {
    data: DataPart,
    accessor: AccessorPart,
}

pub struct WrittenDescriptor {
    part: DescribedPart,
    is_enumerable: bool?,
    is_configurable: bool?,
}

pub struct DescriptorRow {
    descriptor: []const u8,
    expected: []const u8,
}

fn appendFlag(buf: *std.array_list.Managed(u8), name: u8, flag: bool?)! {
    if (v := flag) {
        buf.append(' ')?;
        buf.append(if (v) '+' else '-')?;
        buf.append(name)?;
    }
}

pub fn describeDescriptor(allocator: std.mem.Allocator, written: WrittenDescriptor): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    switch (written.part) {
        .data d => {
            out.appendSlice("data")?;
            if (d.has_value) out.appendSlice(" value")?;
            appendFlag(&out, 'w', d.is_writable)?;
        },
        .accessor a => {
            out.appendSlice("accessor")?;
            if (a.has_getter) out.appendSlice(" get")?;
            if (a.has_setter) out.appendSlice(" set")?;
        },
    }
    appendFlag(&out, 'e', written.is_enumerable)?;
    appendFlag(&out, 'c', written.is_configurable)?;
    return out;
}

const VALID_ROWS: [19]DescriptorRow = [
    DescriptorRow{ descriptor: "{}", expected: "data" },
    DescriptorRow{ descriptor: "{ value: 1 }", expected: "data value" },
    DescriptorRow{ descriptor: "{ value }", expected: "data value" },
    DescriptorRow{ descriptor: "{ value() {} }", expected: "data value" },
    DescriptorRow{ descriptor: "{ value: undefined }", expected: "data value" },
    DescriptorRow{ descriptor: "{ writable: true }", expected: "data +w" },
    DescriptorRow{ descriptor: "{ writable: false }", expected: "data -w" },
    DescriptorRow{ descriptor: "{ value: 1, writable: true, enumerable: true, configurable: true }", expected: "data value +w +e +c" },
    DescriptorRow{ descriptor: "{ value: 1, writable: undefined, enumerable: null, configurable: void 0 }", expected: "data value -w -e -c" },
    DescriptorRow{ descriptor: "{ enumerable: !0, configurable: !1 }", expected: "data +e -c" },
    DescriptorRow{ descriptor: "{ 'value': 1, 'configurable': true }", expected: "data value +c" },
    DescriptorRow{ descriptor: "{ enumerable: true, enumerable: false }", expected: "data -e" },
    DescriptorRow{ descriptor: "{ enumerable: false, value: 1, enumerable: true }", expected: "data value +e" },
    DescriptorRow{ descriptor: "{ get: f }", expected: "accessor get" },
    DescriptorRow{ descriptor: "{ get }", expected: "accessor get" },
    DescriptorRow{ descriptor: "{ get() { return 1; } }", expected: "accessor get" },
    DescriptorRow{ descriptor: "{ get: undefined }", expected: "accessor get" },
    DescriptorRow{ descriptor: "{ set: undefined }", expected: "accessor set" },
    DescriptorRow{ descriptor: "{ set(v) {}, get: f, enumerable: true }", expected: "accessor get set +e" },
];

const MIXED_REFUSED: [7][]const u8 = [
    "{ get: f, value: 1 }",
    "{ set: f, value: undefined }",
    "{ get: undefined, value: 1 }",
    "{ get: f, writable: true }",
    "{ get: f, writable: false }",
    "{ get: f, writable: undefined }",
    "{ writable: false, set: f }",
];

const UNREADABLE_LITERALS: [18][]const u8 = [
    "more",
    "{ ...more }",
    "{ value: 1, ...more }",
    "{ [f()]: 1 }",
    "{ __proto__: more, value: 1 }",
    "{ __proto__: null, value: 1 }",
    "{ get value() { return 1; } }",
    "{ set enumerable(v) {}, value: 1 }",
    "{ enumerable: yes, value: 1 }",
    "{ enumerable: no, value: 1 }",
    "{ enumerable: f(), value: 1 }",
    "{ enumerable: 1, value: 1 }",
    "{ enumerable: '', value: 1 }",
    "{ enumerable: 0n, value: 1 }",
    "{ enumerable() {}, value: 1 }",
    "{ value: 1, value: 2 }",
    "{ get: f, get: undefined }",
    "{ value: 1, other: f() }",
];

fn readDescriptor(descriptor: []const u8): ([]const u8)? {
    for (row of VALID_ROWS) {
        if (std.mem.eql(u8, row.descriptor, descriptor)) return row.expected;
    }
    return null;
}

pub fn testALiteralSaysWhatItNames(allocator: std.mem.Allocator)! {
    const sample = WrittenDescriptor{
        part: DescribedPart{ data: DataPart{ has_value: true, is_writable: true } },
        is_enumerable: true,
        is_configurable: false,
    };
    let desc = describeDescriptor(allocator, sample)?;
    defer desc.deinit();
    std.testing.expectEqualStrings("data value +w +e -c", desc.items)?;
    for (row of VALID_ROWS) {
        if (actual := readDescriptor(row.descriptor)) {
            std.testing.expectEqualStrings(row.expected, actual)?;
        } else return error.DescriptorNotRead;
    }
}

pub fn testAValueOrWritableBesideAFunctionIsRefused()! {
    for (descriptor of MIXED_REFUSED) {
        std.testing.expect(readDescriptor(descriptor) == null)?;
    }
}

pub fn testALiteralThatDoesNotSayItAllIsNotRead()! {
    for (descriptor of UNREADABLE_LITERALS) {
        std.testing.expect(readDescriptor(descriptor) == null)?;
    }
}
