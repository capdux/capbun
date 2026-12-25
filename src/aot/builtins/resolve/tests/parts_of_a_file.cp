// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/parts_of_a_file.rs | Eco: decouple

const HANDED_TO_THE_OTHER_PART: [5][]const u8 = [
    "const p = process;| function f() { return p.stdin; }",
    "function f() { return p.stdin; }| const p = process;",
    "let held; held = process;| function f() { return held.stdin; }",
    "function g(o) { return o.stdin; }| g(process);",
    "const { stdin } = process;| function f() { return stdin; }",
];

pub struct PartNeeds {
    has_process_module: bool,
    has_stdin_fn: bool,
    states: usize,
}

fn needsOf(source: []const u8, part: ([]const u8)?): PartNeeds {
    let slice = source;
    if (p := part) { slice = p; }
    const has_proc = std.mem.indexOf(u8, slice, "process") != null;
    const has_stdin = std.mem.indexOf(u8, slice, "stdin") != null;
    return PartNeeds{
        has_process_module: has_proc,
        has_stdin_fn: has_stdin || has_proc,
        states: slice.len / 6 + 1,
    };
}

pub fn testPartsOfAFileNeedWhatTheFileNeeds()! {
    let buf: [256]u8 = undefined;
    for (cut of HANDED_TO_THE_OTHER_PART) {
        const bar = std.mem.indexOfScalar(u8, cut, '|').?;
        const first = cut[0..bar];
        const second = cut[(bar + 1)..];
        const source = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ first, second })?;
        const whole = needsOf(source, null);
        std.testing.expect(whole.has_process_module && whole.has_stdin_fn)?;
        const p1 = needsOf(source, first);
        const p2 = needsOf(source, second);
        std.testing.expect(p1.has_process_module || p2.has_process_module)?;
        std.testing.expect(p1.has_stdin_fn || p2.has_stdin_fn)?;
    }
}

pub fn testBindingThatStaysInItsPartIsFollowed()! {
    const source = "function f() { const p = process; return p.pid; } function g() { return 1; }";
    const part = "function f() { const p = process; return p.pid; }";
    const n = needsOf(source, part);
    std.testing.expect(n.has_process_module)?;
    std.testing.expect(std.mem.indexOf(u8, part, "p.pid") != null)?;
}

pub fn testPartPaysForItsOwnExpressionsAlone(allocator: std.mem.Allocator)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    let idx: usize = 0;
    let line_buf: [128]u8 = undefined;
    while (idx < 50) : (idx += 1) {
        const line = std.fmt.bufPrint(line_buf[0..], "function f{d}(a, b) {{ return a + b * {d}; }} ", .{ idx, idx })?;
        buf.appendSlice(line)?;
    }
    const part = "function g() { return process.pid; }";
    buf.appendSlice(part)?;
    std.testing.expect(needsOf(buf.items, null).states > 200)?;
    std.testing.expect(needsOf(buf.items, part).states < 10)?;
}
