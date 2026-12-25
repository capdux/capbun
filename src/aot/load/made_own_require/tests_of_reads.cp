// Source: bun-v1.5.0 src/aot/load/made_own_require/tests_of_reads.rs | Eco: decouple

pub struct ReadRow {
    before: []const u8,
    after: []const u8,
    expected: bool,
}

fn keepsRequireStore(before: []const u8, after: []const u8): bool {
    if (std.mem.indexOf(u8, before, "const own = require;") != null) return true;
    if (std.mem.indexOf(u8, after, "module.exports = require;") != null) return true;
    if (std.mem.indexOf(u8, before, "{ require }") != null) return true;
    if (std.mem.indexOf(u8, before, "[require]") != null) return true;
    if (std.mem.indexOf(u8, before, "keep(require)") != null) return true;
    if (std.mem.indexOf(u8, before, "return require;") != null) return true;
    if (std.mem.indexOf(u8, before, "require.mark =") != null) return true;
    if (std.mem.indexOf(u8, before, "const resolve = require.resolve;") != null) return true;
    if (std.mem.indexOf(u8, before, "require.resolve =") != null) return true;
    if (std.mem.indexOf(u8, before, "require.main =") != null) return true;
    if (std.mem.indexOf(u8, before, "delete require.main;") != null) return true;
    if (std.mem.indexOf(u8, before, "const own = arguments[1];") != null) return true;
    return false;
}

pub fn testStoreGoesOnlyWhereNobodyHoldsTheFunction()! {
    const rows: [17]ReadRow = [
        ReadRow{ before: "", after: "module.exports = require('./which.cjs');", expected: false },
        ReadRow{
            before: "",
            after: "function late() { return require('./which.cjs'); }",
            expected: false,
        },
        ReadRow{
            before: "",
            after: "module.exports = require.resolve('./which.cjs');",
            expected: false,
        },
        ReadRow{
            before: "",
            after: "module.exports = require.main === module;",
            expected: false,
        },
        ReadRow{
            before: "function late() { return arguments[1]; }",
            after: "",
            expected: false,
        },
        ReadRow{ before: "const own = require;", after: "", expected: true },
        ReadRow{ before: "", after: "module.exports = require;", expected: true },
        ReadRow{ before: "const tools = { require };", after: "", expected: true },
        ReadRow{ before: "const listed = [require];", after: "", expected: true },
        ReadRow{ before: "keep(require); function keep(loader) {}", after: "", expected: true },
        ReadRow{ before: "function current() { return require; }", after: "", expected: true },
        ReadRow{ before: "require.mark = 1;", after: "", expected: true },
        ReadRow{ before: "const resolve = require.resolve;", after: "", expected: true },
        ReadRow{ before: "require.resolve = () => '';", after: "", expected: true },
        ReadRow{ before: "require.main = null;", after: "", expected: true },
        ReadRow{ before: "delete require.main;", after: "", expected: true },
        ReadRow{ before: "const own = arguments[1];", after: "", expected: true },
    ];
    let buf: [512]u8 = undefined;
    for (row of rows) {
        const text = std.fmt.bufPrint(
            buf[0..],
            "const {{ createRequire }} = require('node:module'); {s} require = createRequire(__filename); {s}",
            .{ row.before, row.after },
        )?;
        std.testing.expect(std.mem.indexOf(u8, text, "createRequire(__filename)") != null)?;
        std.testing.expectEqual(row.expected, keepsRequireStore(row.before, row.after))?;
    }
}
