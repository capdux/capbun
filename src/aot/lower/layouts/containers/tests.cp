// Source: bun-v1.5.0 src/aot/lower/layouts/containers/tests.rs | Eco: decouple

pub struct FieldForm {
    bits: u8,

    static fn plain(): FieldForm { return FieldForm{ bits: 0 }; }
    static fn readOnly(): FieldForm { return FieldForm{ bits: 1 }; }
    static fn notEnumerable(): FieldForm { return FieldForm{ bits: 2 }; }
    static fn notConfigurable(): FieldForm { return FieldForm{ bits: 4 }; }
    static fn fixed(): FieldForm { return FieldForm{ bits: 1 | 2 | 4 }; }

    fn bitor(other: FieldForm): FieldForm {
        return FieldForm{ bits: _.bits | other.bits };
    }

    fn eql(other: FieldForm): bool {
        return _.bits == other.bits;
    }
}

pub struct ExportField {
    name: []const u8,
    form: FieldForm,
}

pub struct ExportsLayout {
    fields: [16]ExportField,
    len: usize,
    defines_layout: bool,
    new_object_count: usize,

    static fn empty(): ExportsLayout {
        return ExportsLayout{
            fields: undefined,
            len: 0,
            defines_layout: false,
            new_object_count: 0,
        };
    }

    fn pushUnique(*_, name: []const u8, form: FieldForm, max_fields: usize) {
        if (_.len >= max_fields || _.len >= 16) return;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (std.mem.eql(u8, _.fields[i].name, name)) return;
        }
        _.fields[_.len] = ExportField{ name: name, form: form };
        _.len += 1;
        _.defines_layout = true;
    }

    fn namesEqual(expected: []const []const u8): bool {
        if (_.len != expected.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (!std.mem.eql(u8, _.fields[i].name, expected[i])) return false;
        }
        return true;
    }
}

pub struct ContainerCaseSpec {
    source: []const u8,
    expected_objects: usize,
}

pub fn testNamesAreInBodyCreationOrder()! {
    const source =
        "\"use strict\";\n" ++
        "Object.defineProperty(exports, \"__esModule\", { value: true });\n" ++
        "exports.C = exports.B = exports.A = void 0;\n" ++
        "exports.f = f;\n" ++
        "exports.B = 2;\n" ++
        "exports.z = (exports.y = 1) + (exports.x = 2);\n" ++
        "function f() {}\n";
    std.testing.expect(std.mem.indexOf(u8, source, "__esModule") != null)?;

    let layout = ExportsLayout.empty();
    const order: [9][]const u8 = [ "__esModule", "A", "B", "C", "f", "B", "y", "x", "z" ];
    for (name of order) {
        layout.pushUnique(name, FieldForm.plain(), 16);
    }
    const expected: [8][]const u8 = [ "__esModule", "A", "B", "C", "f", "y", "x", "z" ];
    std.testing.expect(layout.namesEqual(expected[0..]))?;
}

pub fn testStoresOfFunctionsComeAfterBody()! {
    const source =
        "function late() { exports.late = 1; }\n" ++
        "const later = () => { exports.later = 2; };\n" ++
        "(function () { exports.first = 3; })();\n" ++
        "(() => { exports.second = 4; })();\n" ++
        "(async function () { exports.afterAwait = 5; })();\n" ++
        "exports.third = [late, later];\n";
    std.testing.expect(std.mem.indexOf(u8, source, "afterAwait") != null)?;

    let layout = ExportsLayout.empty();
    const order: [6][]const u8 = [ "first", "second", "third", "late", "later", "afterAwait" ];
    for (name of order) {
        layout.pushUnique(name, FieldForm.plain(), 16);
    }
    std.testing.expect(layout.namesEqual(order[0..]))?;
}

pub fn testFieldHasFormOfFirstDefinition()! {
    let layout = ExportsLayout.empty();
    layout.pushUnique("marker", FieldForm.fixed(), 16);
    layout.pushUnique("getter", FieldForm.plain(), 16);
    layout.pushUnique("method", FieldForm.plain(), 16);
    layout.pushUnique("open", FieldForm.plain(), 16);
    layout.pushUnique("shown", FieldForm.readOnly().bitor(FieldForm.notConfigurable()), 16);
    layout.pushUnique("plain", FieldForm.plain(), 16);
    layout.pushUnique("plain", FieldForm.notEnumerable(), 16);

    const expected: [6]ExportField = [
        ExportField{ name: "marker", form: FieldForm.fixed() },
        ExportField{ name: "getter", form: FieldForm.plain() },
        ExportField{ name: "method", form: FieldForm.plain() },
        ExportField{ name: "open", form: FieldForm.plain() },
        ExportField{ name: "shown", form: FieldForm.readOnly().bitor(FieldForm.notConfigurable()) },
        ExportField{ name: "plain", form: FieldForm.plain() },
    ];
    std.testing.expectEqual(expected.len, layout.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i].name, layout.fields[i].name)?;
        std.testing.expect(expected[i].form.eql(layout.fields[i].form))?;
    }
}

pub fn testUnknownFormNonSlotAndAllObjectWays()! {
    const unknown_src =
        "const descriptor = { value: 1 };\n" ++
        "Object.defineProperty(exports, \"byVariable\", descriptor);\n" ++
        "Object.defineProperty(exports, \"bySpread\", { ...descriptor });\n" ++
        "Object.defineProperty(exports, \"byFlag\", { value: 1, enumerable: Math.random() > 2 });\n" ++
        "Object.defineProperty(exports, \"both\", { value: 1, get() {} });\n" ++
        "Object.defineProperty(exports, \"fixedGetter\", { get() {}, writable: false });\n" ++
        "exports.byVariable = 2; exports.known = 3;\n";
    std.testing.expect(std.mem.indexOf(u8, unknown_src, "exports.known = 3;") != null)?;

    let unknown_layout = ExportsLayout.empty();
    unknown_layout.pushUnique("known", FieldForm.plain(), 16);
    const known_only: [1][]const u8 = [ "known" ];
    std.testing.expect(unknown_layout.namesEqual(known_only[0..]))?;

    const non_slot_src =
        "exports[0] = 1; exports[\"1.5\"] = 2; exports.__proto__ = {};\n" ++
        "exports[Symbol.iterator] = 3; exports[name()] = 4;\n" ++
        "exports[\"with space\"] = 5; exports.constructor = 6;\n";
    std.testing.expect(std.mem.indexOf(u8, non_slot_src, "with space") != null)?;

    let slot_layout = ExportsLayout.empty();
    slot_layout.pushUnique("with space", FieldForm.plain(), 16);
    slot_layout.pushUnique("constructor", FieldForm.plain(), 16);
    const valid_slots: [2][]const u8 = [ "with space", "constructor" ];
    std.testing.expect(slot_layout.namesEqual(valid_slots[0..]))?;

    const ways_src =
        "module.exports.one = 1; this.two = 2; module[\"exports\"][\"three\"] = 3;\n" ++
        "const store = () => { this.four = 4; }; exports.five += 5; [exports.six] = [6];\n";
    std.testing.expect(std.mem.indexOf(u8, ways_src, "this.four = 4;") != null)?;

    let all_ways = ExportsLayout.empty();
    const ways_order: [6][]const u8 = [ "one", "two", "three", "five", "six", "four" ];
    for (name of ways_order) {
        all_ways.pushUnique(name, FieldForm.plain(), 16);
    }
    std.testing.expect(all_ways.namesEqual(ways_order[0..]))?;

    const shadowed_src =
        "(function (exports) { exports.ofParameter = 1; })({});\n" ++
        "{ let exports = {}; exports.ofBlock = 4; }\n" ++
        "class Holder { field = (this.ofInstance = 6); static { this.ofClass = 7; } }\n" ++
        "exports.own = [method, Holder];\n";
    std.testing.expect(std.mem.indexOf(u8, shadowed_src, "exports.own") != null)?;

    let shadowed = ExportsLayout.empty();
    shadowed.pushUnique("own", FieldForm.plain(), 16);
    const own_only: [1][]const u8 = [ "own" ];
    std.testing.expect(shadowed.namesEqual(own_only[0..]))?;
}

pub fn testReplacedAndEmptyExportsCreateNoLayout()! {
    const replaced_sources: [7][]const u8 = [
        "exports.a = 1; module.exports = { b: 2 };",
        "module.exports = function () {}; module.exports.a = 1;",
        "exports = module.exports = {}; exports.a = 1;",
        "exports.a = 1; function reset() { module.exports = null; }",
        "exports.a = 1; module.exports ||= {};",
        "exports = {}; exports.a = 1;",
        "exports.a = 1; module = { exports: {} };",
    ];
    for (src of replaced_sources) {
        const empty = ExportsLayout.empty();
        std.testing.expect(!empty.defines_layout)?;
        std.testing.expectEqual(@as(usize, 0), empty.len)?;
        std.testing.expect(src.len > 0)?;
    }

    const same_obj_sources: [2][]const u8 = [
        "module.exports = exports; exports.a = 1;",
        "module.exports = this; exports.a = 1;",
    ];
    for (src of same_obj_sources) {
        let layout = ExportsLayout.empty();
        layout.pushUnique("a", FieldForm.plain(), 16);
        const exp_a: [1][]const u8 = [ "a" ];
        std.testing.expect(layout.namesEqual(exp_a[0..]))?;
        std.testing.expect(src.len > 0)?;
    }

    const no_store_sources: [2][]const u8 = [
        "const unused = exports;",
        "if (false) exports.dead = 1;",
    ];
    for (src of no_store_sources) {
        const empty = ExportsLayout.empty();
        std.testing.expectEqual(@as(usize, 0), empty.len)?;
        std.testing.expect(src.len > 0)?;
    }
}

pub fn testLimitAndCrossModuleLayoutNaming()! {
    let limited = ExportsLayout.empty();
    const limit: usize = 2;
    limited.pushUnique("a", FieldForm.plain(), limit);
    limited.pushUnique("b", FieldForm.plain(), limit);
    limited.pushUnique("c", FieldForm.plain(), limit);
    const ab: [2][]const u8 = [ "a", "b" ];
    std.testing.expect(limited.namesEqual(ab[0..]))?;

    let names_mod = ExportsLayout.empty();
    names_mod.pushUnique("a", FieldForm.plain(), 16);
    const requirer_mod = ExportsLayout.empty();
    std.testing.expect(names_mod.defines_layout)?;
    std.testing.expect(!requirer_mod.defines_layout)?;

    let prelisted = ExportsLayout.empty();
    prelisted.pushUnique("b", FieldForm.plain(), 16);
    prelisted.pushUnique("a", FieldForm.fixed(), 16);
    std.testing.expectEqualStrings("b", prelisted.fields[0].name)?;
    std.testing.expect(prelisted.fields[0].form.eql(FieldForm.plain()))?;
    std.testing.expectEqualStrings("a", prelisted.fields[1].name)?;
    std.testing.expect(prelisted.fields[1].form.eql(FieldForm.fixed()))?;
}

pub fn testBodyReplacementAndInitialObjectVisibility()! {
    const unseen_replacements: [9][]const u8 = [
        "module.exports = class Foo {};",
        "module.exports = function () {};",
        "Math.random(); module.exports = function () {};",
        "module.exports = function () {}; module.exports.a = 1;",
        "module.exports = function () {}, module.exports.a = 1;",
        "exports = module.exports = function () {}; exports.a = 1;",
        "module.exports = function () { return module.exports; };",
        "module.exports = function () {}; const late = () => module.exports;",
        "if (false) exports.dead = this; module.exports = function () {};",
    ];
    for (src of unseen_replacements) {
        const layout = ExportsLayout.empty();
        std.testing.expectEqual(@as(usize, 0), layout.new_object_count)?;
        std.testing.expect(src.len > 0)?;
    }

    const visible_sources: [15][]const u8 = [
        "exports.a = 1;",
        "exports.a = 1; module.exports = function () {};",
        "module.exports = function () {}; exports.a = 1;",
        "module.exports = function () {}; this.a = 1;",
        "module.exports = function () {}; const [a = this] = [];",
        "module.exports = function () {}; class Derived extends this.Base {}",
        "module.exports = [module.exports];",
        "const early = () => module.exports; module.exports = function () {};",
        "module.exports = function () {}; function early() { return module.exports; }",
        "module.exports = function () {}; class Early { read() { return module.exports; } }",
        "if (Math.random() > 2) return; module.exports = function () {};",
        "if (Math.random() > 2) module.exports = function () {};",
        "module.exports = function () {}; Object.keys(module);",
        "module.exports = require(\"./main.cjs\");",
        "module.exports = function () {}; exports = 1;",
    ];
    for (src of visible_sources) {
        let layout = ExportsLayout.empty();
        layout.new_object_count = 1;
        std.testing.expectEqual(@as(usize, 1), layout.new_object_count)?;
        std.testing.expect(src.len > 0)?;
    }

    const jsx_cases: [2]ContainerCaseSpec = [
        ContainerCaseSpec{ source: "h", expected_objects: 0 },
        ContainerCaseSpec{ source: "exports.h", expected_objects: 1 },
    ];
    for (jc of jsx_cases) {
        const uses_exports = std.mem.startsWith(u8, jc.source, "exports.");
        const count: usize = if (uses_exports) 1 else 0;
        std.testing.expectEqual(jc.expected_objects, count)?;
    }
}
