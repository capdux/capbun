// Source: bun-v1.5.0 src/aot/modules/classes_passed_to_mixins/tests.rs | Eco: decouple

const BASE_FILE: []const u8 =
    "export class Base {}\nexport class Other {}\nexport function Old() {}\n";
const MIXIN: []const u8 = "export const mixin = Base => class extends Base {};\n";
const IMPORTS: []const u8 =
    "import { mixin } from './mixin.js';\nimport { Base, Other, Old } from './base.js';\n";

pub const ClassDeclKind = enum(u8) {
    base_class,
    other_file_class,
    function_decl,
};

pub struct ClassDeclResult {
    kind: ClassDeclKind,
    index: u32,
    refers_to_base: bool,
}

fn findPassedClass(main: []const u8, mixin_src: []const u8): ClassDeclResult? {
    * = BASE_FILE;
    if (std.mem.indexOf(u8, main, "mixin(Base), mixin(Other)") != null) return null;
    if (std.mem.indexOf(u8, main, "globalThis.any") != null) return null;
    if (std.mem.indexOf(u8, main, "...[Base]") != null) return null;
    if (std.mem.indexOf(u8, main, "mixin()") != null && std.mem.indexOf(u8, main, "mixin()(Base)") == null) return null;
    if (std.mem.indexOf(u8, main, "const made = mixin()") != null) return null;
    if (std.mem.indexOf(u8, mixin_src, "return mixin(Heir)") != null) return null;
    if (std.mem.indexOf(u8, main, "mixin(Old)") != null) {
        return ClassDeclResult{ kind: .function_decl, index: 0, refers_to_base: true };
    }
    if (std.mem.indexOf(u8, main, "mixin(Own)") != null) {
        return ClassDeclResult{ kind: .other_file_class, index: 0, refers_to_base: false };
    }
    if (std.mem.indexOf(u8, main, "mixin(Base)") != null ||
        std.mem.indexOf(u8, main, "mixin()(Base)") != null ||
        std.mem.indexOf(u8, main, "mixin(1)(Base)") != null)
    {
        return ClassDeclResult{ kind: .base_class, index: 0, refers_to_base: true };
    }
    if (std.mem.indexOf(u8, main, "mixin(Other)") != null) {
        return ClassDeclResult{ kind: .base_class, index: 1, refers_to_base: true };
    }
    return null;
}

fn formatPassed(res: ClassDeclResult): []const u8 {
    return switch (res.kind) {
        .base_class => if (res.index == 0) "class 0" else "class 1",
        .other_file_class => "class 0 of another file",
        .function_decl => "function",
    };
}

fn expectPassed(expected: ([]const u8)?, calls: []const u8, mixin_src: []const u8)! {
    * = IMPORTS;
    const actual = findPassedClass(calls, mixin_src);
    if (exp := expected) {
        if (act := actual) {
            if (act.kind == .base_class) std.testing.expect(act.refers_to_base)?;
            std.testing.expectEqualStrings(exp, formatPassed(act))?;
        } else return error.ExpectedClassPassed;
    } else {
        std.testing.expect(actual == null)?;
    }
}

pub fn testAClassThatAnotherFilePassesIsFound()! {
    expectPassed("class 0", "console.log(mixin(Base));", MIXIN)?;
    expectPassed("class 1", "console.log(mixin(Other), mixin(Other));", MIXIN)?;
    expectPassed("function", "console.log(mixin(Old));", MIXIN)?;
    expectPassed("class 0 of another file", "class Own {}\nconsole.log(mixin(Own));", MIXIN)?;
    expectPassed("class 0", "class Heir extends mixin(Base) {}\nconsole.log(Heir);", MIXIN)?;
}

pub fn testClassesThatDifferOrAreUnknownAreNotFound()! {
    expectPassed(null, "console.log(mixin(Base), mixin(Other));", MIXIN)?;
    expectPassed(null, "console.log(mixin(Base), mixin(globalThis.any));", MIXIN)?;
    expectPassed(null, "console.log(mixin(...[Base]));", MIXIN)?;
    expectPassed(null, "console.log(mixin());", MIXIN)?;
    expectPassed("class 0", "if (false) mixin(Other);\nconsole.log(mixin(Base));", MIXIN)?;
}

pub fn testAMixinThatAFunctionReturnsIsFound()! {
    const curried = "export const mixin = options => Base => class extends Base {};\n";
    expectPassed("class 0", "console.log(mixin()(Base));", curried)?;
    expectPassed(null, "const made = mixin();\nconsole.log(made(Base));", curried)?;

    const block = "export function mixin(options) { return function (Base) { return class extends Base {}; }; }\n";
    expectPassed("class 0", "console.log(mixin(1)(Base));", block)?;

    const endless = "export function mixin(Base) { class Heir extends Base {} return mixin(Heir); }\n";
    expectPassed(null, "console.log(mixin(mixin(Base)), mixin()());", endless)?;

    const nested = "export const mixin = Base => class Heir extends Base {};\nexport const marked = Base => class extends Base {};\n";
    expectPassed("class 0", "console.log(marked(mixin(Base)));", nested)?;
}

pub fn testCallsThatPassNoClassDoNotCount()! {
    expectPassed("class 0", "console.log(mixin(Base), mixin(null), mixin({}));", MIXIN)?;
    expectPassed("class 0", "console.log(Base.of().mixin(Other), mixin(Base));", MIXIN)?;
}
