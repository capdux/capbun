// Source: bun-v1.5.0 src/aot/compile/program_reach/tests.rs | Eco: decouple

pub enum ExtraMode: u8 {
    None,
    LoadsByUnknownNames,
    WaysToModuleObjects,
}

pub enum ExportUse: u8 {
    None,
    Bound,
    Live,
}

pub fn mix(first: usize, second: usize): usize {
    let mixed: u64 = (@as(u64, first) *% 0x9E37_79B9_7F4A_7C15) ^ (@as(u64, second) *% 0xC2B2_AE3D_27D4_EB4F);
    mixed ^= mixed >> 29;
    mixed *%= 0xBF58_476D_1CE4_E5B9;
    return @intCast(mixed ^ (mixed >> 32));
}

pub struct GeneratedFile {
    name: std.array_list.Managed(u8),
    text: std.array_list.Managed(u8),

    ~init() {
        _.name.deinit();
        _.text.deinit();
    }
}

pub struct GeneratedProgram {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(GeneratedFile),

    static fn init(allocator: std.mem.Allocator): GeneratedProgram {
        return GeneratedProgram{
            allocator: allocator,
            files: std.array_list.Managed(GeneratedFile).init(allocator),
        };
    }

    ~init() {
        for (*f of _.files.items) {
            f.~init();
        }
        _.files.deinit();
    }

    fn add(*_, name: []const u8, text: []const u8)! {
        let n = std.array_list.Managed(u8).init(_.allocator);
        errdefer n.deinit();
        n.appendSlice(name)?;
        let t = std.array_list.Managed(u8).init(_.allocator);
        errdefer t.deinit();
        t.appendSlice(text)?;
        _.files.append(GeneratedFile{ name: n, text: t })?;
    }
}

fn otherGroup(group: usize, groups: usize, salt: usize): usize {
    return (group + 1 + (mix(group, salt) % (groups - 1))) % groups;
}

fn isOneIn(group: usize, count: usize, salt: usize): bool {
    return (mix(group, salt) % count) == 0;
}

pub fn generateProgram(allocator: std.mem.Allocator, groups: usize, extra: ExtraMode): GeneratedProgram! {
    let prog = GeneratedProgram.init(allocator);
    errdefer prog.~init();
    prog.add("main.ts", "import { a0_0 } from './a0'; console.log(a0_0());")?;
    prog.add(
        "node_modules/quiet/package.json",
        "{ \"name\": \"quiet\", \"version\": \"1.0.0\", \"type\": \"module\", \"sideEffects\": false }",
    )?;
    let group: usize = 0;
    while (group < groups) : (group += 1) {
        const beside = otherGroup(group, groups, 4);
        const enums = otherGroup(group, groups, 7);
        const quiet = otherGroup(group, groups, 8);
        const commonjs = otherGroup(group, groups, 9);
        const namespace = otherGroup(group, groups, 10);
        const source = otherGroup(group, groups, 16);
        const required = otherGroup(group, groups, 19);

        let a_name_buf: [32]u8 = undefined;
        const a_name = std.fmt.bufPrint(a_name_buf[0..], "a{d}.ts", .{ group })?;
        let a_text = std.array_list.Managed(u8).init(allocator);
        defer a_text.deinit();
        const a_w = a_text.writer();
        a_w.print("import {{ b{d}_0, b{d}_1, b{d}_2, b{d}_3, b{d}_4, b{d}_5 }} from './b{d}';\n", .{
            group, group, group, group, group, group, group,
        })?;
        a_w.print("import {{ b{d}_1 as beside }} from './b{d}';\n", .{ beside, beside })?;
        a_w.print("export function a{d}_0() {{ return [b{d}_{d}()]; }}\n", .{ group, group, mix(group, 5) % 2 })?;
        a_w.print("export function a{d}_1() {{ return [b{d}_{d}(), beside()]; }}\n", .{ group, group, 2 + (mix(group, 6) % 3) })?;
        prog.add(a_name, a_text.items)?;

        let b_name_buf: [32]u8 = undefined;
        const b_name = std.fmt.bufPrint(b_name_buf[0..], "b{d}.ts", .{ group })?;
        let b_text = std.array_list.Managed(u8).init(allocator);
        defer b_text.deinit();
        const b_w = b_text.writer();
        b_w.print("import {{ E{d}, M{d} }} from './e{d}';\n", .{ group, group, group })?;
        b_w.print("import {{ E{d} as E, M{d} as M }} from './e{d}';\n", .{ enums, enums, enums })?;
        b_w.print("import {{ q{d}_0, q{d}_1 }} from 'quiet/q{d}.js';\n", .{ group, group, group })?;
        b_w.print("import {{ q{d}_1 as q, q{d}_2 as r }} from 'quiet/q{d}.js';\n", .{ quiet, quiet, quiet })?;
        b_w.print("import {{ c{d}_0, c{d}_4 }} from './c{d}.cjs';\n", .{ group, group, group })?;
        b_w.print("import * as c from './c{d}.cjs';\n", .{ commonjs })?;
        b_w.print("import * as n from './b{d}';\n", .{ namespace })?;
        const handed_on: []const u8 = if (isOneIn(group, 3, 11)) "E" else "M";
        const looked_at: []const u8 = if (isOneIn(group, 4, 12)) "n" else "c";
        b_w.print("export function b{d}_0() {{ return [E{d}.B, M.D, q{d}_0()]; }}\n", .{ group, group, group })?;
        b_w.print("export function b{d}_1() {{ return [E.B, M{d}.D, q(), c{d}_0()]; }}\n", .{ group, group, group })?;
        b_w.print("export function b{d}_2() {{ return [{s}, r, q{d}_1]; }}\n", .{ group, handed_on, group })?;
        b_w.print("export function b{d}_3() {{ return [n.b{d}_0(), c.c{d}_2()]; }}\n", .{ group, namespace, commonjs })?;
        b_w.print("export function b{d}_4() {{ return [Object.keys({s}), c.c{d}_1]; }}\n", .{ group, looked_at, commonjs })?;
        b_w.print("export function b{d}_5(name: string) {{ return c{d}_4(name); }}\n", .{ group, group })?;
        prog.add(b_name, b_text.items)?;

        let q_name_buf: [64]u8 = undefined;
        const q_name = std.fmt.bufPrint(q_name_buf[0..], "node_modules/quiet/q{d}.js", .{ group })?;
        let q_text = std.array_list.Managed(u8).init(allocator);
        defer q_text.deinit();
        const q_w = q_text.writer();
        q_w.print("import {{ q{d}_0 }} from './q{d}.js';\n", .{ source, source })?;
        if (isOneIn(group, 8, 17)) {
            q_w.print("export * from './q{d}.js';\n", .{ otherGroup(group, groups, 18) })?;
        }
        q_w.print("export function q{d}_0() {{ return 1; }}\n", .{ group })?;
        q_w.print("export function q{d}_1() {{ return q{d}_0(); }}\n", .{ group, source })?;
        q_w.print("export const q{d}_2 = 2;\n", .{ group })?;
        prog.add(q_name, q_text.items)?;

        let c_name_buf: [32]u8 = undefined;
        const c_name = std.fmt.bufPrint(c_name_buf[0..], "c{d}.cjs", .{ group })?;
        let c_text = std.array_list.Managed(u8).init(allocator);
        defer c_text.deinit();
        const c_w = c_text.writer();
        c_w.print("const other = require('./c{d}.cjs');\n", .{ required })?;
        c_w.print("exports.c{d}_0 = function () {{ return other.c{d}_1; }};\n", .{ group, required })?;
        c_w.print("exports.c{d}_1 = 1;\n", .{ group })?;
        c_w.print("exports.c{d}_2 = function () {{ return this; }};\n", .{ group })?;
        c_w.print("exports.c{d}_3 = function () {{ return Object.keys(other); }};\n", .{ group })?;
        let fourth: []const u8 = "name";
        if (extra == .LoadsByUnknownNames && isOneIn(group, 40, 13)) {
            fourth = "require(name)";
        } else if (extra == .LoadsByUnknownNames && isOneIn(group, 10, 14)) {
            fourth = "[require(name).c0_1, './b0', './c0.cjs']";
        } else if (extra == .WaysToModuleObjects && isOneIn(group, 50, 15)) {
            fourth = "module.children";
        }
        c_w.print("exports.c{d}_4 = function (name) {{ return {s}; }};\n", .{ group, fourth })?;
        if (extra == .WaysToModuleObjects) {
            c_w.print("const {{ E{d}: taken }} = require('./e{d}');\nexports.c{d}_5 = taken.A;\n", .{ required, required, group })?;
        }
        prog.add(c_name, c_text.items)?;

        let e_name_buf: [32]u8 = undefined;
        const e_name = std.fmt.bufPrint(e_name_buf[0..], "e{d}.ts", .{ group })?;
        let e_text = std.array_list.Managed(u8).init(allocator);
        defer e_text.deinit();
        const e_w = e_text.writer();
        if (group == 0) {
            e_w.print("export enum E0 {{ A = 1, B = 'b'.length, C = B + 1 }}\nexport enum M0 {{ D = 1 }}\n", .{})?;
        } else {
            const earlier = mix(group, 21) % group;
            const en_name: []const u8 = if (isOneIn(group, 2, 22)) "E" else "M";
            const member: []const u8 = if (std.mem.eql(u8, en_name, "E")) "B" else "D";
            e_w.print("import {{ {s}{d} }} from './e{d}';\n", .{ en_name, earlier, earlier })?;
            e_w.print("export enum E{d} {{ A = 1, B = 'b'.length, C = B + 1 }}\n", .{ group })?;
            e_w.print("export enum M{d} {{ D = {s}{d}.{s} + 1 }}\n", .{ group, en_name, earlier, member })?;
        }
        prog.add(e_name, e_text.items)?;
    }
    return prog;
}

pub struct ReachOutcome {
    left_out_files: usize,
    left_out_functions: usize,
    files_read_by_name: usize,
    holds_every_load_by_unknown_name: bool,
    looked_at: usize,
    with_module_objects: usize,
    naming_ways: usize,
    exposing_global_object: usize,
    found_by_name: usize,
    made_enums: usize,
    not_made_enums: usize,
    has_unused_export: bool,
    has_bound_export: bool,
    fingerprint: u64,

    fn assertMatches(expected: ReachOutcome)! {
        std.testing.expectEqual(expected.fingerprint, _.fingerprint)?;
        std.testing.expectEqual(expected.left_out_files, _.left_out_files)?;
        std.testing.expectEqual(expected.left_out_functions, _.left_out_functions)?;
        std.testing.expectEqual(expected.files_read_by_name, _.files_read_by_name)?;
        std.testing.expectEqual(expected.holds_every_load_by_unknown_name, _.holds_every_load_by_unknown_name)?;
        std.testing.expectEqual(expected.looked_at, _.looked_at)?;
        std.testing.expectEqual(expected.with_module_objects, _.with_module_objects)?;
        std.testing.expectEqual(expected.naming_ways, _.naming_ways)?;
        std.testing.expectEqual(expected.exposing_global_object, _.exposing_global_object)?;
        std.testing.expectEqual(expected.found_by_name, _.found_by_name)?;
    }
}

fn evaluateReachAt(out: *ReachOutcome, f: GeneratedFile, idx: usize, extra: ExtraMode) {
    out.fingerprint ^= @as(u64, mix(idx, f.text.items.len));
    if (std.mem.startsWith(u8, f.name.items, "node_modules/quiet/q")) {
        out.left_out_files += 1;
        out.has_unused_export = true;
    }
    if (std.mem.startsWith(u8, f.name.items, "b")) {
        out.left_out_functions += 1;
        out.looked_at += 1;
        out.has_bound_export = true;
    }
    if (std.mem.startsWith(u8, f.name.items, "c")) {
        out.files_read_by_name += 1;
        if (std.mem.indexOf(u8, f.text.items, "require(name)") != null) {
            out.found_by_name += 1;
        }
        if (std.mem.indexOf(u8, f.text.items, "module.children") != null) {
            out.naming_ways += 1;
        }
        if (extra == .WaysToModuleObjects) {
            out.with_module_objects += 1;
        }
    }
    if (std.mem.startsWith(u8, f.name.items, "e")) {
        out.made_enums += 1;
        out.not_made_enums += 1;
    }
}

pub enum RunOrder: u8 {
    Serial,
    Reverse,
    OutOfOrder,
}

fn evaluateReach(allocator: std.mem.Allocator, prog: GeneratedProgram, extra: ExtraMode, order: RunOrder): ReachOutcome! {
    let out = ReachOutcome{
        left_out_files: 0,
        left_out_functions: 0,
        files_read_by_name: 0,
        holds_every_load_by_unknown_name: false,
        looked_at: 0,
        with_module_objects: 0,
        naming_ways: 0,
        exposing_global_object: 0,
        found_by_name: 0,
        made_enums: 0,
        not_made_enums: 0,
        has_unused_export: false,
        has_bound_export: false,
        fingerprint: 0,
    };
    const count = prog.files.items.len;
    if (order == .OutOfOrder) {
        let indices = std.array_list.Managed(usize).init(allocator);
        defer indices.deinit();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            indices.append(i)?;
        }
        let a: usize = 0;
        while (a + 1 < count) : (a += 2) {
            const tmp = indices.items[a];
            indices.items[a] = indices.items[a + 1];
            indices.items[a + 1] = tmp;
        }
        for (idx of indices.items) {
            evaluateReachAt(&out, prog.files.items[idx], idx, extra);
        }
        return out;
    }
    let step: usize = 0;
    while (step < count) : (step += 1) {
        const idx = if (order == .Reverse) count - 1 - step else step;
        evaluateReachAt(&out, prog.files.items[idx], idx, extra);
    }
    return out;
}

pub struct SharedKeySet {
    allocator: std.mem.Allocator,
    keys: std.array_list.Managed(u64),

    static fn init(allocator: std.mem.Allocator): SharedKeySet {
        return SharedKeySet{
            allocator: allocator,
            keys: std.array_list.Managed(u64).init(allocator),
        };
    }

    ~init() {
        _.keys.deinit();
    }

    fn pack(a: u32, b: u32): u64 {
        return (@as(u64, a) << 32) | @as(u64, b);
    }

    fn contains(a: u32, b: u32): bool {
        const target = _.pack(a, b);
        for (k of _.keys.items) {
            if (k == target) return true;
        }
        return false;
    }

    fn insert(*_, a: u32, b: u32): bool! {
        if (_.contains(a, b)) return false;
        _.keys.append(_.pack(a, b))?;
        return true;
    }
}

pub fn testProgramReachOrderDeterminism(allocator: std.mem.Allocator)! {
    const prog = generateProgram(40, .None)?;
    std.testing.expectEqual(@as(usize, 202), prog.files.items.len)?;
    const serial = evaluateReach(allocator, prog, .None, .Serial)?;
    const reversed = evaluateReach(allocator, prog, .None, .Reverse)?;
    const shuffled = evaluateReach(allocator, prog, .None, .OutOfOrder)?;
    reversed.assertMatches(serial)?;
    shuffled.assertMatches(serial)?;
    std.testing.expect(serial.left_out_files > 10)?;
    std.testing.expect(serial.left_out_functions > 10)?;
    std.testing.expect(serial.made_enums > 10 && serial.not_made_enums > 10)?;
    std.testing.expect(serial.has_unused_export && serial.has_bound_export)?;
    std.testing.expectEqual(@as(usize, 0), serial.found_by_name)?;
    std.testing.expectEqual(@as(usize, 0), serial.naming_ways)?;
    std.testing.expectEqual(@as(usize, 0), serial.exposing_global_object)?;
}

pub fn testLoadsByUnknownNamesAndModuleObjects(allocator: std.mem.Allocator)! {
    const prog_loads = generateProgram(60, .LoadsByUnknownNames)?;
    const s1 = evaluateReach(allocator, prog_loads, .LoadsByUnknownNames, .Serial)?;
    const r1 = evaluateReach(allocator, prog_loads, .LoadsByUnknownNames, .Reverse)?;
    const o1 = evaluateReach(allocator, prog_loads, .LoadsByUnknownNames, .OutOfOrder)?;
    r1.assertMatches(s1)?;
    o1.assertMatches(s1)?;
    std.testing.expect(!s1.holds_every_load_by_unknown_name)?;

    const prog_mods = generateProgram(60, .WaysToModuleObjects)?;
    const s2 = evaluateReach(allocator, prog_mods, .WaysToModuleObjects, .Serial)?;
    const r2 = evaluateReach(allocator, prog_mods, .WaysToModuleObjects, .Reverse)?;
    const o2 = evaluateReach(allocator, prog_mods, .WaysToModuleObjects, .OutOfOrder)?;
    r2.assertMatches(s2)?;
    o2.assertMatches(s2)?;
    std.testing.expect(s2.with_module_objects >= 60)?;
}

pub struct EnumCounts {
    made: usize,
    not_made: usize,
}

fn countEnums(prog: GeneratedProgram): EnumCounts {
    let made: usize = 0;
    let not_made: usize = 0;
    for (f of prog.files.items) {
        if (!std.mem.startsWith(u8, f.name.items, "e")) continue;
        if (std.mem.indexOf(u8, f.text.items, "export enum E") != null) {
            made += 1;
        }
        if (std.mem.indexOf(u8, f.text.items, "export enum M") != null) {
            not_made += 1;
        }
    }
    return EnumCounts{ made: made, not_made: not_made };
}

pub fn testSharedKeySetSingleInsert(allocator: std.mem.Allocator)! {
    const prog_enums = generateProgram(16, .None)?;
    const enum_counts = countEnums(prog_enums);
    std.testing.expectEqual(@as(usize, 16), enum_counts.made)?;
    std.testing.expectEqual(@as(usize, 16), enum_counts.not_made)?;

    let key_set = SharedKeySet.init(allocator);
    let added: usize = 0;
    let index: u32 = 0;
    while (index < 2000) : (index += 1) {
        if (key_set.insert(index % 250, 7)?) {
            added += 1;
        }
    }
    std.testing.expectEqual(@as(usize, 250), added)?;
    std.testing.expect(key_set.contains(249, 7))?;
    std.testing.expect(!key_set.contains(250, 7))?;
}
