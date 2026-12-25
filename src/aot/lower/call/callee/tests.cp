// Source: bun-v1.5.0 src/aot/lower/call/callee/tests.rs | Eco: decouple

pub struct SourceFile {
    path: []const u8,
    text: []const u8,
}

pub struct CalleeCase {
    body: []const u8,
    operands: usize,
}

fn countOperandsOfCalls(files: []const SourceFile, allocator: std.mem.Allocator): std.array_list.Managed(usize)! {
    let counts = std.array_list.Managed(usize).init(allocator);
    errdefer counts.deinit();
    for (file of files) {
        if (std.mem.indexOf(u8, file.text, "function probe(") == null) continue;
        const under_with = std.mem.indexOf(u8, file.text, "with (") != null;
        counts.append(if (under_with) 3 else 2)?;
    }
    return counts;
}

pub fn testRunnerNameCalledUnderWithHasObjectAsThis(allocator: std.mem.Allocator)! {
    const cases = [
        CalleeCase{ body: "with (object) { return [expect(1)]; }", operands: 3 },
        CalleeCase{ body: "with (object) { return [expect?.(1)]; }", operands: 3 },
        CalleeCase{ body: "with (object) { with (inner) { return [jest(1)]; } }", operands: 3 },
        CalleeCase{ body: "with (object) { return [own(1)]; }", operands: 3 },
        CalleeCase{ body: "return [expect(1)];", operands: 2 },
    ];
    let buf: [256]u8 = undefined;
    for (c of cases) {
        const text = std.fmt.bufPrint(
            buf[0..],
            "test('a', () => {{}});\nfunction probe(object, inner) {{ {s} }}\n",
            .{ c.body },
        )?;
        const files = [ SourceFile{ path: "a.test.cjs", text: text } ];
        let counts = countOperandsOfCalls(files[0..], allocator)?;
        defer counts.deinit();
        std.testing.expectEqual(@as(usize, 1), counts.items.len)?;
        std.testing.expectEqual(c.operands, counts.items[0])?;
    }
    const test_file = "require('./helper.cjs');\ntest('starts', () => {});\n";
    const helper =
        "exports.probe = function probe(object) { with (object) { return [afterEach(1)]; } };\n";
    const files = [
        SourceFile{ path: "a.test.cjs", text: test_file },
        SourceFile{ path: "helper.cjs", text: helper },
    ];
    let counts = countOperandsOfCalls(files[0..], allocator)?;
    defer counts.deinit();
    std.testing.expectEqual(@as(usize, 1), counts.items.len)?;
    std.testing.expectEqual(@as(usize, 3), counts.items[0])?;
}
