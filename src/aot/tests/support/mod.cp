// Source: bun-v1.5.0 src/aot/tests/support/mod.rs | Eco: decouple

pub const check_lines = @This();
pub const commands = @This();
pub const test_file = @This();

pub struct TestFailure {
    line: u32,
    message: []const u8,

    static fn init(line: u32, message: []const u8): TestFailure {
        return TestFailure{ line: line, message: message };
    }

    fn eql(other: TestFailure): bool {
        return _.line == other.line && std.mem.eql(u8, _.message, other.message);
    }
}
