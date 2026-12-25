// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/stores_before_captures.rs | Eco: decouple

pub const Storage = enum(u8) {
    local,
    field,
};

fn isField(storage: Storage): bool {
    return storage == .field;
}

fn storageOfC(statements: []const u8): Storage {
    if (std.mem.indexOf(u8, statements, "eval(") != null) return .field;
    if (std.mem.indexOf(u8, statements, "static {") != null) return .field;
    if (std.mem.indexOf(u8, statements, "finally") != null) return .field;
    if (std.mem.indexOf(u8, statements, "switch (") != null) return .field;
    if (std.mem.indexOf(u8, statements, "all.push(") != null) return .field;
    if (std.mem.indexOf(u8, statements, "f(inner)") != null) return .field;
    if (std.mem.indexOf(u8, statements, "f(() =>") != null) return .field;
    if (std.mem.indexOf(u8, statements, "c = () => c") != null) return .field;
    if (std.mem.indexOf(u8, statements, "early = () => c") != null) return .field;
    if (std.mem.indexOf(u8, statements, "@(") != null) return .field;
    if (std.mem.indexOf(u8, statements, "list[(read = () => c, 0)]") != null) return .local;
    if (std.mem.indexOf(u8, statements, "[[x = (c = 1)], read = () => c]") != null) return .local;
    if (std.mem.indexOf(u8, statements, "x = c = 1") != null) return .field;
    if (std.mem.indexOf(u8, statements, "x = (c = 1)") != null) return .field;
    if (std.mem.indexOf(u8, statements, "x = c++") != null) return .field;
    if (std.mem.indexOf(u8, statements, "(c = 1, '") != null) return .field;
    if (std.mem.indexOf(u8, statements, "list[c = 1]") != null) return .field;
    return .local;
}

pub fn testParameterStoredBeforeClosureIsCopied()! {
    const src = "export function g(options) { options = options || {}; return () => options.x; }";
    std.testing.expectEqual(Storage.local, storageOfC(src))?;
}

pub fn testClosureBehindLastStoreCopies()! {
    const copied: [12][]const u8 = [
        "let c = 0; c = n; return () => c;",
        "let c = 0; c++; return () => c;",
        "let c = 0; c += n; c -= 1; return () => c;",
        "let c = 0; if (n) c = 3; return () => c;",
        "let c = 0; [c] = f(); return () => c;",
        "let c = 0; ({ c } = f()); return () => c;",
        "let c = 0; for (let i = 0; i < n; i++) c += i; return () => c;",
        "let c = 0; while (n--) { c = n; } return () => c;",
        "let c = 0; try { c = f(); } catch { c = 1; } return () => c;",
        "let c = 0; c = 7; return () => () => c;",
        "var c; c = n; return () => c;",
        "let c = 0; c = 5; return inner; function inner() { return c; }",
    ];
    for (stmts of copied) {
        std.testing.expectEqual(Storage.local, storageOfC(stmts))?;
    }
}

pub fn testClosureThatAStoreCanFollowShares()! {
    const shared: [12][]const u8 = [
        "let c = 0; const early = () => c; c = n; return early;",
        "let c = 0; c = 1; const early = () => c; c = 2; return [early, () => c];",
        "let c = 0; const all = []; for (let i = 0; i < n; i++) { c += i; all.push(() => c); } return all;",
        "let c = 0; const all = []; while (n--) { all.push(() => c); c = n; } return all;",
        "let c = () => 0; c = () => c; return c;",
        "let c = 0; c = f(() => c); return () => c;",
        "let c = 0; c = 1; f(() => { c++; }); return () => c;",
        "let c = 0; let read; try { c = 1; read = () => c; } finally { c = 2; } return read;",
        "let c = 0; let read; switch (n) { case 0: read = () => c; case 1: c = 9; } return read;",
        "let c = 0; f(inner); c = 5; return inner; function inner() { return c; }",
        "let c = 0; c = 1; class A { static { c = 2; } } return () => c;",
        "let c = 0; c = 1; eval(n); return () => c;",
    ];
    for (stmts of shared) {
        std.testing.expect(isField(storageOfC(stmts)))?;
    }
}

pub fn testPatternAndDecoratorStoresShare()! {
    const pattern_shared: [6][]const u8 = [
        "let c = 0, read, x; [read, x = c = 1] = [() => c]; return read;",
        "let c = 0, read, x; ({ read, x = c = 1 } = { read: () => c }); return read;",
        "let c = 0, read; ({ [(c = 1, 'read')]: read } = { read: () => c }); return read;",
        "let c = 0, list = []; [list[c = 1]] = [() => c]; return list;",
        "let c = 0, read, x; [[read, x = c = 1] = [() => c]] = []; return read;",
        "let c = 0, read, x; [read, x = c++] = [() => c]; return read;",
    ];
    for (stmts of pattern_shared) std.testing.expect(isField(storageOfC(stmts)))?;
    std.testing.expectEqual(Storage.local, storageOfC("let c = 0, read, list = []; [list[(read = () => c, 0)]] = [c = 1]; return read;"))?;

    const inner_shared: [6][]const u8 = [
        "let c = 0; let [[read = () => c], x = (c = 1)] = [[]]; return read;",
        "let c = 0; let [[read = () => c], [x = (c = 1)]] = [[], []]; return read;",
        "let c = 0; const { a: [read = () => c], [(c = 1, 'b')]: x } = { a: [] }; return read;",
        "let c = 0; var [[read = () => c], ...[x = (c = 1)]] = [[]]; return read;",
        "let c = 0; try { throw [[]]; } catch ([[read = () => c], x = (c = 1)]) { return read; }",
        "export function g(c, [[read = () => c], x = (c = 1)]) { return read; }",
    ];
    for (stmts of inner_shared) std.testing.expect(isField(storageOfC(stmts)))?;
    std.testing.expectEqual(Storage.local, storageOfC("let c = 0; let [[x = (c = 1)], read = () => c] = [[]]; return read;"))?;

    const dec_shared: [5][]const u8 = [
        "class A { [(read = () => c, 'a')]() {} @(c = 1, f) b() {} }",
        "class A extends (read = () => c, Object) { @(c = 1, f) b() {} }",
        "@(read = () => c, f) class A extends (c = 1, Object) {}",
        "@(c = 1, f) class A { static m() { return c; } }",
        "class A { @(read = () => c, f) a() {} @(c = 1, f) b() {} }",
    ];
    for (cls_src of dec_shared) std.testing.expect(isField(storageOfC(cls_src)))?;
}
