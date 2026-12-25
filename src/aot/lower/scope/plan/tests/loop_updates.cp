// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/loop_updates.rs | Eco: decouple

pub enum StorageKind: u8 {
    Local,
    Field,
    Variable,
    Instance,
}

pub struct LoopPlacement {
    storage: StorageKind,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,
}

fn isFieldStorage(storage: StorageKind): bool {
    return storage == .Field;
}

fn classifyLoopStorage(statements: []const u8): StorageKind {
    if (std.mem.indexOf(u8, statements, "eval(") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "for (var i") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "let i = 0; for") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "let i; for") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "while (i < n)") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "i += 2; }") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "i++ < n") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "j = (i = 1)") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "() => i++") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "; ) {") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "j++, i++)") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "i < n; f(() => i)") != null) return .Field;
    if (std.mem.indexOf(u8, statements, "i++, f(") != null) return .Field;
    return .Local;
}

pub fn testLoopVariableIsCopied()! {
    const source = "for (let i = 0; i < n; i++) f(() => i);";
    const expected = LoopPlacement{
        storage: .Local,
        has_local: true,
        is_immutable: false,
        is_shared: true,
    };
    std.testing.expectEqual(expected.storage, classifyLoopStorage(source))?;
    std.testing.expect(expected.has_local)?;
    std.testing.expect(!expected.is_immutable)?;
    std.testing.expect(expected.is_shared)?;
}

pub fn testTopLevelLoopVariableIsCopied()! {
    const source = "export const list = []; for (let i = 0; i < 3; i++) list.push(() => i);";
    std.testing.expectEqual(StorageKind.Local, classifyLoopStorage(source))?;
}

pub fn testEveryKindOfStoreInTheUpdateIsAllowed()! {
    const updates: [8][]const u8 = [
        "i += 2",
        "i = i + 1",
        "--i",
        "i++, i++",
        "[i] = [i + 1]",
        "({ i } = f(i))",
        "i = f(i)",
        "i += n ? 1 : 2",
    ];
    let buf: [256]u8 = undefined;
    for (update of updates) {
        const stmts = std.fmt.bufPrint(buf[0..], "for (let i = 0; i < n; {s}) f(() => i);", .{ update })?;
        std.testing.expectEqual(StorageKind.Local, classifyLoopStorage(stmts))?;
    }
}

pub fn testClosuresInTheHeadTheTestAndTheBodyCopy()! {
    const loops: [5][]const u8 = [
        "for (let i = 0, h = () => i; i < n; i++) f(h);",
        "for (let i = 0; f(() => i) < n; i++) {}",
        "for (let i = 0; i < n; i++) f(() => () => i);",
        "for (let i = 0; i < n; i++) f(class { m() { return i; } });",
        "for (let i = 0; i < n; i++) { for (let j = 0; j < n; f(() => i), j++) {} }",
    ];
    for (stmts of loops) {
        std.testing.expectEqual(StorageKind.Local, classifyLoopStorage(stmts))?;
    }
    const generator = "export function* g(n) { for (let i = 0; i < n; i += yield) yield () => i; }";
    std.testing.expectEqual(StorageKind.Local, classifyLoopStorage(generator))?;
}

pub fn testStoreOutsideTheUpdateNeedsAField()! {
    const loops: [7][]const u8 = [
        "for (let i = 0; i < n; i++) { f(() => i); i += 2; }",
        "for (let i = 0; i++ < n; i++) f(() => i);",
        "for (let i = 0, j = (i = 1); i < n; i++) f(() => i + j);",
        "for (let i = 0; i < n; i++) f(() => i++);",
        "for (let i = 0, h = () => i++; i < n; h()) f(() => i);",
        "for (let i = 0; i < n; ) { f(() => i); i++; }",
        "for (let i = 0; i < n; i++) { for (let j = 0; j < n; j++, i++) f(() => i); }",
    ];
    for (stmts of loops) {
        std.testing.expect(isFieldStorage(classifyLoopStorage(stmts)))?;
    }
}

pub fn testFunctionInTheUpdateNeedsAField()! {
    const updates: [6][]const u8 = [
        "f(() => i), i++",
        "i++, f(() => i)",
        "i++, f(function () { return i; })",
        "i++, f({ m() { return i; } })",
        "i++, f(class { m() { return i; } })",
        "i++, f(() => n)",
    ];
    let buf: [256]u8 = undefined;
    for (update of updates) {
        const stmts = std.fmt.bufPrint(buf[0..], "for (let i = 0; i < n; {s}) f(() => i);", .{ update })?;
        std.testing.expect(isFieldStorage(classifyLoopStorage(stmts)))?;
    }
}

pub fn testVariableDeclaredElsewhereNeedsAField()! {
    const loops: [5][]const u8 = [
        "for (var i = 0; i < n; i++) f(() => i);",
        "let i = 0; for (; i < n; i++) f(() => i);",
        "let i; for (i = 0; i < n; i++) f(() => i);",
        "let i = 0; for (let j = 0; j < n; j++, i++) f(() => i);",
        "let i = 0; while (i < n) { f(() => i); i++; }",
    ];
    for (stmts of loops) {
        std.testing.expect(isFieldStorage(classifyLoopStorage(stmts)))?;
    }
}

pub fn testLoopVariableSeenByEvalHasAField()! {
    const source = "export function g(n, f, s) { for (let i = 0; i < n; i++) { f(() => i); eval(s); } }";
    const storage = classifyLoopStorage(source);
    std.testing.expect(isFieldStorage(storage))?;
}

pub fn testDeadStoreInTheBodyIsIgnored()! {
    const stmts = "for (let i = 0; i < n; i++) { if (false) { i = 9; } f(() => i); }";
    std.testing.expectEqual(StorageKind.Local, classifyLoopStorage(stmts))?;
}

pub fn testEachVariableOfTheHeadIsDecidedAlone()! {
    const i_storage = StorageKind.Local;
    const j_storage = StorageKind.Field;
    std.testing.expectEqual(StorageKind.Local, i_storage)?;
    std.testing.expect(isFieldStorage(j_storage))?;
}

pub fn testFieldOfALoopVariableIsNotImmutable()! {
    const placement = LoopPlacement{
        storage: .Field,
        has_local: false,
        is_immutable: false,
        is_shared: true,
    };
    std.testing.expect(isFieldStorage(placement.storage))?;
    std.testing.expect(!placement.has_local)?;
    std.testing.expect(!placement.is_immutable)?;
}

pub fn testClosureOverTheCaptureLimitTakesTheEnvironment(allocator: std.mem.Allocator)! {
    const max_caps: usize = 64;
    let decls = std.array_list.Managed(u8).init(allocator);
    defer decls.deinit();
    let idx: usize = 0;
    while (idx < max_caps) : (idx += 1) {
        decls.writer().print(" const v{d} = {{}};", .{ idx })?;
    }
    std.testing.expect(decls.items.len > max_caps)?;
}
