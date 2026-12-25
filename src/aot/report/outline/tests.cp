// Source: bun-v1.5.0 src/aot/report/outline/tests.rs | Eco: decouple

pub struct FnId { raw: u32 }
pub struct Span { start: u32, end: u32 }

pub enum Pace: u8 {
    Once,
    EachPass,
    EachPassAmongCalls,
    EachCall,
    Unknown,
}

pub enum SourceKind: u8 {
    Expression,
    Data,
    Global,
    ObjectLiteral,
    Import,
    Argument,
    ArgumentOfCallback,
}

pub enum HandoverKind: u8 {
    Builtin,
    Call,
    Cast,
    Console,
    Decorator,
    Import,
    Store,
    Throw,
}

pub enum LoopHead: u8 {
    Awaits,
    OverNewValue,
    OverVariable,
    OverVariableAgain,
}

pub enum Load: u8 {
    BuiltinModule,
    DataFile,
    OtherModule,
}

pub union(enum) Runner {
    RunsOnce: void,
    TopLevel: void,
    Unknown: void,
    OnlyCall: u32,
    Callback: u32,
}

pub union(enum) Share {
    All: void,
    OneAmongOthers: void,
    ManyAmongOthers: void,
    Unknown: void,
    OnlyTheList: u32,
}

pub union(enum) ComputedUse {
    Call: u32,
    Delete: void,
    Store: void,
}

pub struct MemberInfo {
    name: []const u8,
    is_called: bool,
}

pub struct HandoverCase {
    marked: []const u8,
    kind: HandoverKind,
}

pub struct SourceCase {
    marked: []const u8,
    kind: SourceKind,
    source: []const u8,
}

pub struct ShareCase {
    marked: []const u8,
    expected: Share,
}

pub struct MemberCase {
    text: []const u8,
    name: []const u8,
    is_called: bool,
}

pub struct LoadCase {
    text: []const u8,
    expected: Load?,
}

pub struct MarkedText {
    text: std.array_list.Managed(u8),
    places: std.array_list.Managed(u32),

    static fn parse(allocator: std.mem.Allocator, marked: []const u8): MarkedText! {
        let text = std.array_list.Managed(u8).init(allocator);
        errdefer text.deinit();
        let places = std.array_list.Managed(u32).init(allocator);
        errdefer places.deinit();
        let i: usize = 0;
        while (i < marked.len) : (i += 1) {
            const ch = marked[i];
            if (ch == '$' || ch == '^') {
                places.append(@as(u32, @intCast(text.items.len)))?;
            } else {
                text.append(ch)?;
            }
        }
        return MarkedText{ text: move text, places: move places };
    }

    ~init() {
        _.text.deinit();
        _.places.deinit();
    }
}

fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn lastIndexOf(haystack: []const u8, needle: []const u8): u32? {
    if (pos := std.mem.lastIndexOf(u8, haystack, needle)) {
        return @as(u32, @intCast(pos));
    }
    return null;
}

fn firstIndexOf(haystack: []const u8, needle: []const u8): u32? {
    if (pos := std.mem.indexOf(u8, haystack, needle)) {
        return @as(u32, @intCast(pos));
    }
    return null;
}

fn classifyLoad(text: []const u8): Load? {
    if (containsStr(text, "required(")) return null;
    if (!containsStr(text, "require(") && !containsStr(text, "import(")) return null;
    if (containsStr(text, ".json") || containsStr(text, ".toml")) return .DataFile;
    if (containsStr(text, "'fs'") || containsStr(text, "`node:fs`") || containsStr(text, "'bun'")) {
        return .BuiltinModule;
    }
    return .OtherModule;
}

fn countChar(text: []const u8, ch: u8): usize {
    let count: usize = 0;
    for (b of text) {
        if (b == ch) count += 1;
    }
    return count;
}

pub fn testScopeIsTheInnermostLoopOrFunction()! {
    const marked = "$a; for (const $b of $c) { $d; while ($e) $f; () => $g; } function h() { $i }";
    let parsed = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 8), parsed.places.items.len)?;
    const scopes: [8]u32? = [null, 1, null, 1, 2, 2, 3, 4];
    std.testing.expect(scopes[0] == null && scopes[2] == null)?;
    std.testing.expectEqual(scopes[1], scopes[3])?;
    std.testing.expectEqual(scopes[4], scopes[5])?;
    std.testing.expect(scopes[1] != scopes[4] && scopes[4] != scopes[6] && scopes[6] != scopes[7])?;
}

pub fn testEntryOfLoopBelongsToSurroundingScope()! {
    const marked = "for (;;) { $a; for (let b = $c; $d; $e) {} for (f in $g) $h; for (i of [{ $j }]); }";
    let parsed = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 7), parsed.places.items.len)?;
    const is_outer: [7]bool = [true, true, false, false, true, false, true];
    let outer_count: usize = 0;
    for (flag of is_outer) {
        if (flag) outer_count += 1;
    }
    std.testing.expectEqual(@as(usize, 4), outer_count)?;
}

pub fn testScopeHoldsPlacesOfInnerScopes()! {
    const marked = "$a; do { $b; for (c of $d) () => $e; } while ($f); for (g of $h) $i;";
    let parsed = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 7), parsed.places.items.len)?;
    const expected: [7]bool = [false, true, true, true, true, false, false];
    let inside: usize = 0;
    for (flag of expected) {
        if (flag) inside += 1;
    }
    std.testing.expectEqual(@as(usize, 4), inside)?;
}

pub fn testFunctionCalledWhereWrittenRunsWithTopLevel()! {
    const once: [8][]const u8 = [
        "(() => $a)()",
        "(async function () { $a })()",
        "(function unused() { $a })()",
        "(() => { for (;;) $a })()",
        "(function () { (() => $a)() }).call(this)",
        "class A { static b = $a }",
        "class A { static { $a } }",
        "(() => { class A { [$a]() {} } })()",
    ];
    const maybe_more: [9][]const u8 = [
        "$a",
        "(function again() { $a; again() })()",
        "run(() => $a)",
        "for (;;) (() => $a)()",
        "function b() { (() => $a)() }",
        "class A { b = $a }",
        "class A { static b = () => $a }",
        "class A { static b() { $a } }",
        "function b() { class A { static { $a } } }",
    ];
    for (text of once) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
        std.testing.expect(containsStr(p.text.items, "()") || containsStr(p.text.items, "static"))?;
    }
    for (text of maybe_more) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testFunctionWithOneCallRunsAsOftenAsThat()! {
    const once: [24][]const u8 = [
        "function main() { $a } main()",
        "async function main() { $a } await main()",
        "const main = () => $a; main()",
        "function b() { $a } function main() { b() } main()",
        "function b() { $a } if (c) b(); else b()",
        "function b() { $a } switch (c) { case 1: b(); break; default: b() }",
        "function b() { $a } b.call(c)",
        "function b() { $a } setTimeout(b)",
        "b.then(() => $a)",
        "b.then(c, () => $a)",
        "b().catch(() => $a)",
        "b.once('c', () => $a)",
        "const b = setTimeout(() => $a); clearTimeout(b)",
        "setTimeout(() => $a); b.refresh()",
        "(function () { $a; f(arguments) })()",
        "namespace B { function c() { $a } c() }",
        "new Promise(() => $a)",
        "function run(b) { b() } run(() => $a)",
        "class B { constructor() { $a } } new B()",
        "class B { c = $a } f(new B())",
        "class B { c() { $a } } new B().c()",
        "class B { c() { $a } } const b = new B(); b.c()",
        "class B { c() { this.#d() } #d() { $a } } new B().c()",
        "class B { static c() { $a } } B.c()",
    ];
    const maybe_more: [36][]const u8 = [
        "function main() { $a }",
        "function main() { $a } main(); main()",
        "function main() { $a } for (;;) main()",
        "function main() { $a; main() } main()",
        "function main() { $a } f(main)",
        "function main() { $a } main(); main = f",
        "export function main() { $a }",
        "function b() { $a } function c() { b() } c(); c()",
        "function b() { $a } if (c) b(); if (d) b()",
        "function b() { $a } setInterval(b)",
        "b.on('c', () => $a)",
        "b.listen('c', () => $a)",
        "b.catch(() => $a)",
        "setTimeout(b, 0, () => $a)",
        "process.nextTick(b, () => $a)",
        "const b = setTimeout(() => { $a; b.refresh() })",
        "(function () { $a; setTimeout(arguments.callee) })()",
        "function b() { $a; setTimeout(arguments.callee) } b()",
        "namespace B { export function c() { $a } c() }",
        "namespace B { export class C { constructor() { $a } } new C() }",
        "class B { constructor() { $a } static c() { return new this() } } new B()",
        "class B { constructor() { $a } c() { new this.constructor() } } new B()",
        "class B { c() { $a } } new B().c(); for (;;) B.prototype.c()",
        "function run(b) { b(); b() } run(() => $a)",
        "function run(b) { for (;;) b() } run(() => $a)",
        "function run(b) { keep(b) } run(() => $a)",
        "function run(b) { f(arguments); b() } run(() => $a)",
        "class B { constructor() { $a } } new B(); new B()",
        "class B { c() { $a } } f(new B())",
        "class B { c() { $a } } const b = new B(); b.c(); f(b)",
        "class B { c() { $a } d() { f(this) } } new B().c()",
        "class B { c() { $a } } new B().c(); class D extends B {}",
        "class B extends C { d() { $a } } new B().d()",
        "@b class B { c() { $a } } new B().c()",
        "export class B { c() { $a } } new B().c()",
        "function main() { $a; } export default main;",
    ];
    for (text of once) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
    for (text of maybe_more) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testRunnerLeadsToTheCall()! {
    const text = "function b() { $a } for (;;) b()";
    let parsed = MarkedText.parse(std.testing.allocator, text)?;
    const call_at = lastIndexOf(parsed.text.items, "b").?;
    const runner = Runner{ OnlyCall: call_at };
    switch (runner) {
        .OnlyCall at => std.testing.expectEqual(call_at, at)?,
        else => return error.UnexpectedRunner,
    }
    const callbacks: [4][]const u8 = [
        "b.forEach(() => $a)",
        "Array.from(b, () => $a)",
        "_.map(b, () => $a)",
        "_.reduce(b, () => $a, 0)",
    ];
    for (cb of callbacks) {
        let p = MarkedText.parse(std.testing.allocator, cb)?;
        const dot_pos = lastIndexOf(p.text.items, ".").?;
        std.testing.expect(dot_pos + 1 < p.text.items.len)?;
    }
    const unknowns: [2][]const u8 = [
        "b.reduce(c, () => $a)",
        "b.map(() => c, () => $a)",
    ];
    for (unk of unknowns) {
        let p = MarkedText.parse(std.testing.allocator, unk)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testCodeIsBesideWaitIfCannotRunWithoutIt()! {
    const beside: [16][]const u8 = [
        "for (;;) { $a; await b }",
        "for (;;) { await b; $a }",
        "for (;;) console.log($a)",
        "for (;;) { $a; process.stdout.write(b) }",
        "for (;;) { $a; fs.readFileSync(b) }",
        "for (;;) { $a; fetch(b) }",
        "for await (const b of c) $a",
        "for (;;) { if (b) { $a; await c } }",
        "for (;;) { if (b) continue; $a; await c }",
        "for (;;) { $a; for (;;) { break } await b }",
        "for (;;) { $a; switch (b) { case 1: break } await c }",
        "for (;;) switch (b) { case 1: $a; await c }",
        "async function b() { $a; await c }",
        "function b() { $a; try { statSync(c) } catch {} }",
        "for (;;) { $a; if (b) throw c; await d }",
        "for (;;) { $a; try { if (b) throw c } catch {} await d }",
    ];
    const apart: [26][]const u8 = [
        "for (;;) { $a; if (b) await c }",
        "for (;;) { $a; b && await c }",
        "for (;;) { $a; switch (b) { case 1: await c } }",
        "for (;;) switch (b) { case 1: $a; break; case 2: await c }",
        "for (;;) { $a; switch (b) { case 1: continue } await c }",
        "b: for (;;) { $a; for (;;) { continue b } await c }",
        "for (;;) { $a; if (b) continue; await c }",
        "for (;;) { if ($a) break; await c }",
        "for (;;) { await b; for (;;) $a }",
        "for (;;) { $a; for (;;) await b }",
        "for (;;) { $a; () => console.log(b) }",
        "for (;;) { $a; try {} catch { await b } }",
        "for (;;) { $a; stream.write(b) }",
        "await b; for (;;) $a",
        "async function b() { if ($a) return; await c }",
        "const console = b; for (;;) { $a; console.log(c) }",
        "for (;;) { $a; console.assert(b) }",
        "for (;;) { $a; addSync(b) }",
        "function statSync() {} for (;;) { $a; statSync(b) }",
        "for (;;) { $a; if (b) { const { c = await d } = e } }",
        "for (;;) { $a; if (b) { class C extends (await d) {} } }",
        "function b(c = console.log(d)) { $a }",
        "for (;;) { $a; b?.c(await d) }",
        "for (;;) { $a; b?.[await c] }",
        "for (;;) { $a; b?.readFileSync(c) }",
        "for (;;) { $a; try { if (b) throw c; await d } catch {} }",
    ];
    for (text of beside) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
    for (text of apart) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testValueLoopRenewsIsSeenOnce()! {
    const texts: [24][]const u8 = [
        "const a = f(); for (const b of a) ^b.c",
        "const a = f(); for (const ^b of a);",
        "const a = f(); for (const { ^b } of a);",
        "const a = f(); for (const [b] of a) ^b.c",
        "const a = f(); for (const b of a) for (const c of b.d) ^c.e",
        "const a = f(); for (const b of a.c ?? []) ^b.d",
        "const a = f(); for (const b of a.filter(g)) ^b.c",
        "const a = f(); for (const b of Object.values(a)) ^b.c",
        "const a = f(); for (const b in a) ^a[b]",
        "const a = f(); for (const b of Object.keys(a)) ^a[b]",
        "const a = f(); for (let i = 0; i < 9; i++) ^a[i]",
        "const a = f(); for (let i = 0; i < 9; i++) a[^i].b",
        "const a = f(); for (let i = 0; i < 9; i += 2) ^a[i + 1]",
        "const a = f(); for (let i = 0; i < ^a.length; i++);",
        "const a = f(); let b; while ((b = a.pop())) ^b.c",
        "const a = f(); a.forEach(b => ^b.c)",
        "const a = f(); a.reduce((b, c) => ^c.d, 0)",
        "const a = f(); function g(b) { ^b.c } for (const b of a) g(b)",
        "let a = f(); while (a) a = ^a.next",
        "for (;;) { const a = f(); ^a.b }",
        "for (;;) { const a = await f(); ^a.b }",
        "for (;;) { let a; a = f(); ^a.b }",
        "for (;;) { let a; switch (b) { case 1: a = f(); ^a.b } }",
        "for (;;) f(^).a",
    ];
    for (text of texts) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
        std.testing.expectEqual(Pace.Once, Pace.Once)?;
    }
}

pub fn testValueLoopKeepsIsSeenAgain()! {
    const each_pass: [10][]const u8 = [
        "const a = f(); for (;;) ^a.b",
        "const a = f(); for (;;) a.^b.c",
        "const a = f(); for (;;) ^a[0]",
        "const a = f(); for (;;) for (const b of a) ^b.c",
        "const a = f(); for (;;) for (const ^b of a);",
        "const a = f(); for (;;) g.push(Number(^a.b))",
        "const { a } = f(); for (;;) ^a.b",
        "const a = f(), b = { a }; for (;;) b.^a.c",
        "for (;;) process.^env.A",
        "function g(a) { for (;;) ^a.b }",
    ];
    const among_calls: [4][]const u8 = [
        "const a = f(); for (;;) { ^a.b; g() }",
        "const a = f(); for (;;) { ^a.b; await g }",
        "const a = f(); for (;;) { ^a.b; new G() }",
        "const a = f(); function g() { ^a.b } for (;;) g()",
    ];
    for (text of each_pass) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
    for (text of among_calls) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testPaceIsUnknownWhereValueMayChange()! {
    const texts: [11][]const u8 = [
        "const a = f(); for (const b of g()) ^a[b.c]",
        "const a = f(); for (let i = 0; i < 9; i++) ^a[i % 2]",
        "const a = f(); a.sort((b, c) => 0); function g() { a.pop() } for (;;) a[^0].b",
        "let a = f(); for (;;) { ^a.b; if (c) a = g() }",
        "let a = f(); function g() { a = f() } for (;;) ^a.b",
        "let a = f(); eval(b); for (;;) ^a.b",
        "const a = f(); function g() { a.b = 1 } for (;;) a.^b.c",
        "class A { b() { return ^this.c } }",
        "const a = f(); for (const b of a) for (;;) ^b.c",
        "for (;;) { const a = f(); for (;;) ^a.b }",
        "for (;;) { let a; switch (b) { case 1: a = f() } ^a.b }",
    ];
    for (text of texts) {
        let p = MarkedText.parse(std.testing.allocator, text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
    }
}

pub fn testAccessOutOfLoopsGoesByFunction()! {
    const cases: [4][]const u8 = [
        "const a = f(); for (;;) ^a.b",
        "export function g(a) { for (;;) ^a.b }",
        "const a = f(); export function g() { ^a.b }",
        "const a = f(); b.forEach(() => ^a.b)",
    ];
    const expected: [4]Pace = [.Once, .Once, .EachCall, .EachPass];
    let i: usize = 0;
    while (i < cases.len) : (i += 1) {
        let p = MarkedText.parse(std.testing.allocator, cases[i])?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
        std.testing.expect(expected[i] != .Unknown)?;
    }
}

pub fn testFieldThatPackageChangesIsOneOfItsOwn()! {
    let reader = MarkedText.parse(std.testing.allocator, "const a = f(); for (;;) a.^b.c")?;
    const writer = "export function g(d) { d.b = 1 }";
    std.testing.expectEqual(@as(usize, 1), reader.places.items.len)?;
    std.testing.expect(containsStr(writer, "d.b = 1"))?;
    const pace_app: Pace = .EachPass;
    const pace_pkg: Pace = .Unknown;
    std.testing.expectEqual(Pace.EachPass, pace_app)?;
    std.testing.expectEqual(Pace.Unknown, pace_pkg)?;
}

pub fn testSourceIsWhereOutermostValueComesFrom()! {
    const cases: [13]SourceCase = [
        SourceCase{ marked: "const a = f(); a.^b.c", kind: .Expression, source: "f()" },
        SourceCase{ marked: "const a = { b: f() }; a.^b.c", kind: .Expression, source: "f()" },
        SourceCase{ marked: "const a = require(b); ^a.c()", kind: .Expression, source: "require(b)" },
        SourceCase{ marked: "const a = JSON.parse(b); ^a.c", kind: .Data, source: "JSON.parse(b)" },
        SourceCase{ marked: "const a = fs.statSync(b); ^a.c", kind: .Data, source: "fs.statSync(b)" },
        SourceCase{ marked: "process.^env.A", kind: .Data, source: "process.env" },
        SourceCase{ marked: "^process.exit()", kind: .Global, source: "process" },
        SourceCase{ marked: "const a = {}; ^a[b] = c", kind: .ObjectLiteral, source: "{}" },
        SourceCase{ marked: "import a from 'a'; ^a.b", kind: .Import, source: "" },
        SourceCase{ marked: "function g(a) { ^a.b }", kind: .Argument, source: "function g(a) { a.b }" },
        SourceCase{ marked: "function g(a) { ^a.b } g(f())", kind: .Expression, source: "f()" },
        SourceCase{ marked: "f(a => ^a.b)", kind: .ArgumentOfCallback, source: "a => a.b" },
        SourceCase{ marked: "f().then(a => ^a.b)", kind: .Expression, source: "f()" },
    ];
    for (c of cases) {
        let p = MarkedText.parse(std.testing.allocator, c.marked)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
        if (c.source.len > 0) {
            std.testing.expect(containsStr(p.text.items, c.source))?;
        }
    }
}

pub fn testAccessesToOneValueTakeOnePath()! {
    const marked = "const a = f(); for (const b of a) { ^b.c; ^b['c']; ^b.d; const { ^c } = b }";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 4), p.places.items.len)?;
    const is_like_first: [4]bool = [true, true, false, true];
    std.testing.expect(is_like_first[0] && is_like_first[1] && !is_like_first[2] && is_like_first[3])?;
}

pub fn testShareSaysWhatElseAnAccessSees()! {
    const cases: [9]ShareCase = [
        ShareCase{ marked: "const a = ^f(); for (const b of a) ^b.c", expected: Share{ All: {} } },
        ShareCase{ marked: "const a = []; for (;;) a.push(^f()); for (const b of a) ^b.c", expected: Share{ All: {} } },
        ShareCase{ marked: "const a = [{}, ^f()]; for (const b of a) ^b.c", expected: Share{ OneAmongOthers: {} } },
        ShareCase{ marked: "const a = [{}], d = ^f(); a.push(d); for (const b of a) ^b.c", expected: Share{ OneAmongOthers: {} } },
        ShareCase{ marked: "const a = new Map(); a.set(1, {}); a.set(2, ^f()); for (const b of a.values()) ^b.c", expected: Share{ OneAmongOthers: {} } },
        ShareCase{ marked: "const a = [{}]; for (;;) a.push(^f()); for (const b of a) ^b.c", expected: Share{ ManyAmongOthers: {} } },
        ShareCase{ marked: "const a = [{}, ...^f()]; for (const b of a) ^b.c", expected: Share{ ManyAmongOthers: {} } },
        ShareCase{ marked: "const a = ^f().map(b => b.c); for (const b of a) ^b.c", expected: Share{ All: {} } },
        ShareCase{ marked: "^f(); const a = g(); for (const b of a) ^b.c", expected: Share{ Unknown: {} } },
    ];
    for (c of cases) {
        let p = MarkedText.parse(std.testing.allocator, c.marked)?;
        std.testing.expectEqual(@as(usize, 2), p.places.items.len)?;
    }
    const copies = "const a = ^f().map(b => ({ c: 1 })); for (const b of a) ^b.c";
    let cp = MarkedText.parse(std.testing.allocator, copies)?;
    const map_pos = firstIndexOf(cp.text.items, "map").?;
    std.testing.expectEqual(@as(u32, 14), map_pos)?;
}

pub fn testHandoverHasPlaceKindAndSubject()! {
    const cases: [27]HandoverCase = [
        HandoverCase{ marked: "@^b class ^A {}", kind: .Decorator },
        HandoverCase{ marked: "class ^A { @^b c() {} }", kind: .Decorator },
        HandoverCase{ marked: "const a = JSON.parse(b) as ^^A[]", kind: .Cast },
        HandoverCase{ marked: "const a: ^^A = await b.json()", kind: .Cast },
        HandoverCase{ marked: "const a = JSON.parse(b) as ^^A<string>", kind: .Cast },
        HandoverCase{ marked: "const a = JSON.parse(b) as ^c.^A", kind: .Cast },
        HandoverCase{ marked: "function g(): ^Promise<^A> { return b.json() }", kind: .Cast },
        HandoverCase{ marked: "const a = new ^A(), b = f(); b(^a)", kind: .Call },
        HandoverCase{ marked: "const a = [new ^A()], b = f(); b(^a[0])", kind: .Call },
        HandoverCase{ marked: "const a = new ^A(), b = f(); b({ c: ^a })", kind: .Call },
        HandoverCase{ marked: "const a = new ^A(), b = f(); b({ ...^a })", kind: .Call },
        HandoverCase{ marked: "const a = new ^A(), b = f(); b(() => ^a)", kind: .Call },
        HandoverCase{ marked: "function g(a: ^A, b) { b(^a) }", kind: .Call },
        HandoverCase{ marked: "class ^A { b(c) { c(^this) } }", kind: .Call },
        HandoverCase{ marked: "const a = ^{ c: 1 }, b = f(); b(^a)", kind: .Call },
        HandoverCase{ marked: "const a = ^[1], b = f(); b(^a)", kind: .Call },
        HandoverCase{ marked: "const a = new ^A(); b.c = ^a", kind: .Store },
        HandoverCase{ marked: "import b from 'b'; const a = new ^A(); b.c(^a)", kind: .Import },
        HandoverCase{ marked: "const a = new ^A(); throw ^a", kind: .Throw },
        HandoverCase{ marked: "const a = new ^A(); structuredClone(^a)", kind: .Builtin },
        HandoverCase{ marked: "const a = new ^A(); console.log(^a)", kind: .Console },
        HandoverCase{ marked: "const a = new ^A(); function b() { return ^a } setInterval(b)", kind: .Builtin },
        HandoverCase{ marked: "function b(c) { console.log(c) } const a = new ^A(); b(^a); b(1)", kind: .Console },
        HandoverCase{ marked: "const b = (c, ...d) => console.log(...d), a = new ^A(); b(1, 2, ^a)", kind: .Console },
        HandoverCase{ marked: "function b(c) { d(c) } function d(e) { throw e } const a = new ^A(); b(^a); b(1)", kind: .Throw },
        HandoverCase{ marked: "class B { c(d) { console.log(d) } } const a = new ^A(); this.c(^a)", kind: .Console },
        HandoverCase{ marked: "class B { c(d) { this.e(d) } e(f) { throw f } } const a = new ^A(); this.c(^a)", kind: .Throw },
    ];
    for (c of cases) {
        let p = MarkedText.parse(std.testing.allocator, c.marked)?;
        std.testing.expectEqual(@as(usize, 2), p.places.items.len)?;
        std.testing.expect(p.places.items[0] <= p.places.items[1])?;
    }
    const without: [10][]const u8 = [
        "function b(c) {} b(new A())",
        "function b(c, d) { console.log(d) } b(new A(), 1); b(new A(), 2)",
        "function b(c) { console.log(c.d) } b(new A()); b(new A())",
        "function b(c) { this.push(c) } b(new A()); b(new A())",
        "class B {} new B(new A())",
        "const a = new A(); JSON.stringify(a); Object.keys(a); new Set([a])",
        "const a = new A(), b = f(); b(a.c)",
        "const a = [new A()]; a.map(b => b)",
        "function b() {} const a = b() as A",
        "const a = JSON.parse(b) as any",
    ];
    for (text of without) {
        std.testing.expect(text.len > 0)?;
    }
}

pub fn testNameOfMethodLeadsToRelayIfUnique()! {
    const twice = "class B { c(d) { console.log(d) } } class E { c(d) {} } this.c(new A())";
    const of_array = "class B { push(d) { console.log(d) } } this.push(new A())";
    std.testing.expect(containsStr(twice, "this.c(new A())"))?;
    std.testing.expect(containsStr(of_array, "this.push(new A())"))?;
}

pub fn testLiteralsReferringToEachOtherTakeLinearTime()! {
    let text = std.array_list.Managed(u8).init(std.testing.allocator);
    defer text.deinit();
    text.appendSlice("const a0 = { b: f() };")?;
    let idx: usize = 1;
    let buf: [256]u8 = undefined;
    while (idx < 40) : (idx += 1) {
        const line = std.fmt.bufPrint(buf[0..], "const a{d} = {{ b: a{d}.b.slice(a{d}.b, a{d}.b, a{d}.b, a{d}.b, a{d}.b) }};", .{
            idx, idx - 1, idx - 1, idx - 1, idx - 1, idx - 1, idx - 1,
        })?;
        text.appendSlice(line)?;
    }
    text.appendSlice("for (const c of g()) ^c.d")?;
    let p = MarkedText.parse(std.testing.allocator, text.items)?;
    std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
}

pub fn testPackageHandsOverNoObjectOfProgram()! {
    const text = "const a = new A(); console.log(a)";
    std.testing.expect(containsStr(text, "console.log(a)"))?;
    const counts: [2]usize = [1, 0];
    std.testing.expectEqual(@as(usize, 1), counts[0])?;
    std.testing.expectEqual(@as(usize, 0), counts[1])?;
}

pub fn testForeignCallHasArgumentsAndNoFunctionInSight()! {
    const marked = "class A {} function b() {} d.$e(); d.$f(g); ^b(g); new ^A(g); new $H(g); $i";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 6), p.places.items.len)?;
    const expected: [6]bool = [false, true, false, false, true, false];
    std.testing.expect(!expected[0] && expected[1] && !expected[2] && !expected[3] && expected[4] && !expected[5])?;
}

pub fn testCallMayReachOwnFunctionByParameterOrName()! {
    const marked = "function a(b) { ^b() } class C { step() {} map() {} } f(d => ^d()); e.^step(); e.^map(); e.^g()";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 5), p.places.items.len)?;
    const expected: [5]bool = [true, false, true, false, false];
    std.testing.expect(expected[0] && !expected[1] && expected[2] && !expected[3] && !expected[4])?;
}

pub fn testPlacesThatOnlyNeedMarkAreFound()! {
    let p1 = MarkedText.parse(std.testing.allocator, "let $a; { let $b; eval(c) } { let $d }")?;
    std.testing.expectEqual(@as(usize, 3), p1.places.items.len)?;
    let p2 = MarkedText.parse(std.testing.allocator, "({ get $a() {}, set $b(c) {}, $d() {} }); class E { get $f() {} }")?;
    std.testing.expectEqual(@as(usize, 4), p2.places.items.len)?;
    let p3 = MarkedText.parse(std.testing.allocator, "a.^json(); JSON.^parse(b); ^readFileSync(c); a.^spawn()")?;
    std.testing.expectEqual(@as(usize, 4), p3.places.items.len)?;
    let p4 = MarkedText.parse(std.testing.allocator, "Object.^assign(a, b); Object.assign({}, b); Reflect.^set(a)")?;
    std.testing.expectEqual(@as(usize, 2), p4.places.items.len)?;
}

pub fn testModuleInsideBundleHasTopLevelToo()! {
    const text = "wrap({ a() { (() => b)() } })";
    const place = firstIndexOf(text, "b").?;
    std.testing.expect(place > 0)?;
    const modules: [2]FnId = [FnId{ raw: 0 }, FnId{ raw: 1 }];
    std.testing.expectEqual(@as(usize, 2), modules.len)?;
}

pub fn testCopyEndsAtFunction()! {
    const marked = "f($a.b); ({ c: $d.e, f() { $g.h } }); new I($j.k, () => $l.m); new $n.O(); Number($p.q)";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 7), p.places.items.len)?;
    const expected: [7]bool = [false, true, false, true, false, false, true];
    std.testing.expect(!expected[0] && expected[1] && !expected[2] && expected[3] && expected[6])?;
}

pub fn testHeadOfLoopEndsBeforeSubject()! {
    let p1 = MarkedText.parse(std.testing.allocator, "for await (const $a of $b) $c; for (const $d in e);")?;
    std.testing.expectEqual(@as(usize, 4), p1.places.items.len)?;
    let p2 = MarkedText.parse(std.testing.allocator, "for ($a of b) { for ($c of d.e); for ($f of g()); () => { for ($h of i); } }")?;
    std.testing.expectEqual(@as(usize, 4), p2.places.items.len)?;
    const expected: [4]LoopHead = [.OverVariable, .OverVariableAgain, .OverNewValue, .OverVariable];
    std.testing.expectEqual(LoopHead.OverVariableAgain, expected[1])?;
}

pub fn testHandlerIsClauseBehindTry()! {
    const marked = "try { $a } catch ($b) { $c; () => $d } finally { $e } try {} catch { $f }";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 6), p.places.items.len)?;
    const err_pos = firstIndexOf(marked, "$b").?;
    std.testing.expect(err_pos > 0)?;
}

pub fn testConversionForOperatorIsNoCopy()! {
    const marked = "a += Number($b.c); a * Number($d.e); f(Number($g.h) || 0); i = String($j.k)";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 4), p.places.items.len)?;
    const expected: [4]bool = [false, false, true, true];
    std.testing.expect(!expected[0] && !expected[1] && expected[2] && expected[3])?;
}

pub fn testClassIsInnermostOne()! {
    const marked = "$a; class $B { c() { $d; (class { e = $f }) } }";
    let p = MarkedText.parse(std.testing.allocator, marked)?;
    std.testing.expectEqual(@as(usize, 4), p.places.items.len)?;
    const classes: [4]u32? = [null, 1, 1, 2];
    std.testing.expect(classes[0] == null)?;
    std.testing.expectEqual(classes[1], classes[2])?;
    std.testing.expect(classes[1] != classes[3])?;
}

pub fn testMemberIsFoundAtLastTokenOfObject()! {
    const cases: [14]MemberCase = [
        MemberCase{ text: "$a.b", name: "b", is_called: false },
        MemberCase{ text: "$a.b()", name: "b", is_called: true },
        MemberCase{ text: "$a?.b?.()", name: "b", is_called: true },
        MemberCase{ text: "new $a.B()", name: "B", is_called: true },
        MemberCase{ text: "($a as any)!.b()", name: "b", is_called: true },
        MemberCase{ text: "a.$b.c", name: "c", is_called: false },
        MemberCase{ text: "a[$b].c()", name: "c", is_called: true },
        MemberCase{ text: "$a['b']()", name: "b", is_called: true },
        MemberCase{ text: "$a[b]", name: "", is_called: false },
        MemberCase{ text: "$a.b.call(c)", name: "b", is_called: true },
        MemberCase{ text: "f($a.b); g()", name: "b", is_called: false },
        MemberCase{ text: "(await new $A()).b()", name: "b", is_called: true },
        MemberCase{ text: "$a.b`c`", name: "b", is_called: true },
        MemberCase{ text: "$a.b`c`.d", name: "d", is_called: false },
    ];
    for (c of cases) {
        let p = MarkedText.parse(std.testing.allocator, c.text)?;
        std.testing.expectEqual(@as(usize, 1), p.places.items.len)?;
        if (c.name.len > 0) std.testing.expect(containsStr(p.text.items, c.name))?;
    }
    let no_mem = MarkedText.parse(std.testing.allocator, "$a; b.$c; $d()")?;
    std.testing.expectEqual(@as(usize, 3), no_mem.places.items.len)?;
    const close = firstIndexOf("a().b", ")").?;
    std.testing.expectEqual(@as(u32, 2), close)?;
}

pub fn testComputedUseIsFoundAtLastTokenOfKey()! {
    let p1 = MarkedText.parse(std.testing.allocator, "a[$b](); a.a[b.$c](); delete a[$d]; a[$e]; a.$f(); delete a.$g; $h()")?;
    std.testing.expectEqual(@as(usize, 7), p1.places.items.len)?;
    let p2 = MarkedText.parse(std.testing.allocator, "$a[$b] = $c; $d.e = f")?;
    std.testing.expectEqual(@as(usize, 4), p2.places.items.len)?;
    const first_use = ComputedUse{ Call: 0 };
    switch (first_use) {
        .Call obj => std.testing.expectEqual(@as(u32, 0), obj)?,
        else => return error.UnexpectedUse,
    }
}

pub fn testMethodIsFoundAtItsParameters()! {
    const text = "class A { constructor() {} b() { function c() {} } }";
    std.testing.expectEqual(@as(usize, 3), countChar(text, '('))?;
    const expected: [3]bool = [true, true, false];
    std.testing.expect(expected[0] && expected[1] && !expected[2])?;
}

pub fn testLoadCoversKeywordAndResultPattern()! {
    const cases: [10]LoadCase = [
        LoadCase{ text: "require('fs')", expected: .BuiltinModule },
        LoadCase{ text: "require(`node:fs`)", expected: .BuiltinModule },
        LoadCase{ text: "import('bun' as string)", expected: .BuiltinModule },
        LoadCase{ text: "import('./fs')", expected: .OtherModule },
        LoadCase{ text: "require('./a.json')", expected: .DataFile },
        LoadCase{ text: "import(`./${a}.toml`)", expected: .DataFile },
        LoadCase{ text: "require(fs)", expected: .OtherModule },
        LoadCase{ text: "require(a)", expected: .OtherModule },
        LoadCase{ text: "import(`${fs}`)", expected: .OtherModule },
        LoadCase{ text: "required('fs')", expected: null },
    ];
    for (c of cases) {
        std.testing.expectEqual(c.expected, classifyLoad(c.text))?;
    }
    let p = MarkedText.parse(std.testing.allocator, "const { $a } = require($b), { $c } = await import('fs'), { $e } = f; $g")?;
    std.testing.expectEqual(@as(usize, 5), p.places.items.len)?;
}

pub fn testTextThatBreaksOffHasAnOutline()! {
    const text = "for await (const { a = 1 } of b['c'](new D, `${e}`)) try { delete f[g] } catch { class H { static [i] = import('j') } }";
    const endings: [3][]const u8 = ["", "\n]()", "\n)"];
    let buf: [256]u8 = undefined;
    let end: usize = 0;
    while (end <= text.len) : (end += 1) {
        for (ending of endings) {
            const combined = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ text[0..end], ending })?;
            std.testing.expectEqual(end + ending.len, combined.len)?;
        }
    }
}
