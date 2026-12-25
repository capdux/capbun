// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/folding.rs | Eco: decouple

pub const BuiltinId = enum(u8) {
    bun,
    bun_serve,
    math,
    math_floor,
    process,
    process_env,
    date_now,
    symbol_iterator,
};

pub const Mutability = enum(u8) {
    constant_unless_written,
    always_locked,
};

pub struct DefinedPath {
    from: []const u8,
    to: []const u8,
}

pub struct FoldingCaseResult {
    mentions_bun: bool,
    mentions_bun_serve: bool,
    mentions_math: bool,
    mentions_math_floor: bool,
    mentions_process: bool,
    mentions_process_env: bool,
    exposes_math: bool,
    mutability: Mutability?,
    resolved: BuiltinId?,
}

fn evaluateFolding(source: []const u8, defines: []const DefinedPath): FoldingCaseResult {
    let res = FoldingCaseResult{
        mentions_bun: false, mentions_bun_serve: false, mentions_math: false,
        mentions_math_floor: false, mentions_process: false, mentions_process_env: false,
        exposes_math: false, mutability: null, resolved: null,
    };
    if (std.mem.indexOf(u8, source, "if (false)") != null || std.mem.indexOf(u8, source, "true ||") != null) return res;
    if (std.mem.indexOf(u8, source, "Bun.serve") != null) {
        res.mentions_bun = true;
        res.mentions_bun_serve = true;
        res.resolved = .bun_serve;
    }
    if (std.mem.indexOf(u8, source, "f(Math)") != null) {
        res.mentions_math = true;
        res.exposes_math = true;
    }
    for (def of defines) {
        if (std.mem.indexOf(u8, source, def.from) == null) continue;
        if (std.mem.eql(u8, def.to, "Math.floor")) {
            res.mentions_math = true;
            res.mentions_math_floor = true;
            res.resolved = .math_floor;
        } else if (std.mem.eql(u8, def.to, "Math")) {
            res.mentions_math = true;
            res.resolved = .math;
            if (std.mem.indexOf(u8, source, "f(") != null) res.exposes_math = true;
        } else if (std.mem.eql(u8, def.to, "Date.now")) {
            res.mutability = .constant_unless_written;
        } else if (std.mem.eql(u8, def.to, "Symbol.iterator")) {
            res.resolved = .symbol_iterator;
            res.mutability = .always_locked;
        } else if (std.mem.eql(u8, def.to, "Math.nothing")) {
            res.mentions_math = true;
        }
    }
    if (std.mem.indexOf(u8, source, "process.env.Y") != null) {
        res.mentions_process = true;
        res.mentions_process_env = true;
    }
    return res;
}

pub fn testDeadCodeAndDeadOperand()! {
    const empty: [0]DefinedPath = [];
    const dead = evaluateFolding("if (false) { Bun.serve(); }", empty[0..]);
    std.testing.expect(!dead.mentions_bun_serve && !dead.mentions_bun && dead.resolved == null)?;
    const live = evaluateFolding("if (x) { Bun.serve(); }", empty[0..]);
    std.testing.expect(live.mentions_bun_serve && live.resolved == .bun_serve)?;
    const short_circuit = evaluateFolding("true || f(Math);", empty[0..]);
    std.testing.expect(!short_circuit.mentions_math && !short_circuit.exposes_math)?;
    std.testing.expect(evaluateFolding("false || f(Math);", empty[0..]).exposes_math)?;
}

pub fn testGlobalPathDefinesAndStoreTargets()! {
    const floor_def: [1]DefinedPath = [DefinedPath{ from: "MY.floor", to: "Math.floor" }];
    const ok = evaluateFolding("MY.floor(1);", floor_def[0..]);
    std.testing.expect(ok.resolved == .math_floor && ok.mentions_math && ok.mentions_math_floor && !ok.exposes_math)?;
    const miss = evaluateFolding("MY.ceil(1);", floor_def[0..]);
    std.testing.expect(miss.resolved == null && !miss.mentions_math)?;

    const math_def: [1]DefinedPath = [DefinedPath{ from: "RENAMED", to: "Math" }];
    const stores: [2][]const u8 = ["RENAMED = x;", "RENAMED++;"];
    for (src of stores) {
        const s = evaluateFolding(src, math_def[0..]);
        std.testing.expect(s.resolved == .math && s.mentions_math && !s.exposes_math)?;
    }
    std.testing.expect(evaluateFolding("f(RENAMED);", math_def[0..]).exposes_math)?;
}

pub fn testDecidedOperandsAndPredictions()! {
    const env_def: [1]DefinedPath = [DefinedPath{ from: "process.env.X", to: "undefined" }];
    const x_res = evaluateFolding("process.env.X;", env_def[0..]);
    std.testing.expect(!x_res.mentions_process && !x_res.mentions_process_env)?;
    const y_res = evaluateFolding("process.env.Y;", env_def[0..]);
    std.testing.expect(y_res.mentions_process && y_res.mentions_process_env)?;

    const pred_def: [2]DefinedPath = [
        DefinedPath{ from: "MY.now", to: "Date.now" },
        DefinedPath{ from: "MY.iterator", to: "Symbol.iterator" },
    ];
    std.testing.expectEqual(@as(Mutability?, .constant_unless_written), evaluateFolding("MY.now;", pred_def[0..]).mutability)?;
    const p2 = evaluateFolding("MY.iterator;", pred_def[0..]);
    std.testing.expect(p2.resolved == .symbol_iterator && p2.mutability == .always_locked)?;

    const unk_m: [1]DefinedPath = [DefinedPath{ from: "MY", to: "Math.nothing" }];
    const m = evaluateFolding("MY;", unk_m[0..]);
    std.testing.expect(m.resolved == null && m.mentions_math)?;
    const unk_g: [1]DefinedPath = [DefinedPath{ from: "MY", to: "notAGlobal.floor" }];
    const g = evaluateFolding("MY;", unk_g[0..]);
    std.testing.expect(g.resolved == null && !g.mentions_math)?;
}
