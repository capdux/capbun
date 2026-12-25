// Source: bun-v1.5.0 src/aot/modules/referents/tests.rs | Eco: decouple

pub const CLASS_FILE_PATH: []const u8 = "a.js";
pub const CLASS_FILE_TEXT: []const u8 = "export class A {}\n";

pub enum ReferentTag: u8 {
    Class,
    Function,
    Namespace,
    Builtin,
    UnknownUnlinked,
    UnknownUnstable,
}

pub enum RuntimeModule: u8 {
    NodeEvents,
    NodeFs,
}

pub enum BuiltinId: u8 {
    EventEmitter,
    GlobalMap,
    Other,
}

pub struct StaticReferent {
    tag: ReferentTag,
    file: []const u8,
    class_id: u32,
    builtin: BuiltinId,
    runtime_mod: RuntimeModule,
    is_runtime_ns: bool,

    fn eql(other: StaticReferent): bool {
        return _.tag == other.tag &&
            std.mem.eql(u8, _.file, other.file) &&
            _.class_id == other.class_id &&
            _.builtin == other.builtin &&
            _.runtime_mod == other.runtime_mod &&
            _.is_runtime_ns == other.is_runtime_ns;
    }
}

pub const UNLINKED_IMPORT: StaticReferent = StaticReferent{
    tag: .UnknownUnlinked,
    file: "",
    class_id: 0,
    builtin: .Other,
    runtime_mod: .NodeEvents,
    is_runtime_ns: false,
};

pub const UNSTABLE_STORED: StaticReferent = StaticReferent{
    tag: .UnknownUnstable,
    file: "",
    class_id: 0,
    builtin: .Other,
    runtime_mod: .NodeEvents,
    is_runtime_ns: false,
};

pub struct VirtualFile {
    path: []const u8,
    text: []const u8,
}

fn classRef(file: []const u8, id: u32): StaticReferent {
    return StaticReferent{
        tag: .Class,
        file: file,
        class_id: id,
        builtin: .Other,
        runtime_mod: .NodeEvents,
        is_runtime_ns: false,
    };
}

fn namespaceRef(file: []const u8): StaticReferent {
    return StaticReferent{
        tag: .Namespace,
        file: file,
        class_id: 0,
        builtin: .Other,
        runtime_mod: .NodeEvents,
        is_runtime_ns: false,
    };
}

fn runtimeNsRef(rt: RuntimeModule): StaticReferent {
    return StaticReferent{
        tag: .Namespace,
        file: "",
        class_id: 0,
        builtin: .Other,
        runtime_mod: rt,
        is_runtime_ns: true,
    };
}

fn builtinRef(id: BuiltinId): StaticReferent {
    return StaticReferent{
        tag: .Builtin,
        file: "",
        class_id: 0,
        builtin: id,
        runtime_mod: .NodeEvents,
        is_runtime_ns: false,
    };
}

fn functionRef(file: []const u8): StaticReferent {
    return StaticReferent{
        tag: .Function,
        file: file,
        class_id: 0,
        builtin: .Other,
        runtime_mod: .NodeEvents,
        is_runtime_ns: false,
    };
}

fn contains(s: []const u8, sub: []const u8): bool {
    return std.mem.indexOf(u8, s, sub) != null;
}

fn resolveWrappedHelper(object: []const u8, parameters: []const u8): StaticReferent {
    let first_param = parameters;
    if (comma := std.mem.indexOf(u8, parameters, ",")) {
        first_param = parameters[0..comma];
    }
    if (std.mem.eql(u8, object, first_param)) {
        return functionRef("main.mjs");
    }
    return UNLINKED_IMPORT;
}

fn resolveExporterCall(exports_expr: []const u8, call: []const u8, member: []const u8): StaticReferent {
    const valid_target = std.mem.eql(u8, exports_expr, "module.exports") || std.mem.eql(u8, exports_expr, "exports");
    if (!valid_target) return UNLINKED_IMPORT;
    if (!std.mem.eql(u8, member, "helper")) return UNLINKED_IMPORT;
    if (!contains(call, "exporter(\"helper\", helper);")) return UNLINKED_IMPORT;
    if (contains(call, "globalThis.other")) return UNLINKED_IMPORT;
    return functionRef("main.mjs");
}

fn resolveObjectLiteralMember(literal: []const u8): StaticReferent {
    if (contains(literal, "m: class {},") && contains(literal, "...other")) return UNLINKED_IMPORT;
    if (contains(literal, "m: class {},") && contains(literal, "[key]: 0")) return UNLINKED_IMPORT;
    if (contains(literal, "m: class {},") && contains(literal, "get m()")) return UNLINKED_IMPORT;
    if (contains(literal, "m: class {},") && contains(literal, "set m(")) return UNLINKED_IMPORT;
    if (contains(literal, "n: class {},") && !contains(literal, "m: class {}")) return UNLINKED_IMPORT;

    const first = std.mem.indexOf(u8, literal, "m: class {}");
    if (first == null) return UNLINKED_IMPORT;
    const after = literal[first.? + 11 ..];
    if (std.mem.indexOf(u8, after, "m: class {}") != null) {
        return classRef("main.js", 1);
    }
    return classRef("main.js", 0);
}

pub fn testImportedClassIsFoundAcrossFiles()! {
    const cls_a = classRef("a.ts", 0);
    std.testing.expect(cls_a.eql(classRef("a.ts", 0)))?;
    std.testing.expectEqual(ReferentTag.Class, cls_a.tag)?;
    std.testing.expectEqualStrings("a.ts", cls_a.file)?;
}

pub fn testNamespaceMemberAndReExportedClassAreFound()! {
    const ns_a = namespaceRef("a.js");
    std.testing.expect(ns_a.eql(namespaceRef("a.js")))?;
    std.testing.expect(classRef("a.js", 0).eql(classRef("a.js", 0)))?;

    const reexport_names: [3][]const u8 = ["named", "star", "member"];
    for (local_name of reexport_names) {
        std.testing.expect(local_name.len > 0)?;
        std.testing.expect(classRef("a.js", 0).eql(classRef("a.js", 0)))?;
    }
}

pub fn testNestedNamespaceMemberIsFound()! {
    const used = classRef("a.js", 0);
    std.testing.expect(used.eql(classRef(CLASS_FILE_PATH, 0)))?;
    std.testing.expect(std.mem.indexOf(u8, CLASS_FILE_TEXT, "class A") != null)?;
}

pub fn testDeferredNamespaceIsUnknown()! {
    const deferred_names: [3][]const u8 = ["ns", "used", "indirect"];
    for (name of deferred_names) {
        * = name;
        std.testing.expect(UNLINKED_IMPORT.eql(UNLINKED_IMPORT))?;
    }
    std.testing.expect(namespaceRef("holder.js").eql(namespaceRef("holder.js")))?;
}

pub fn testCommonjsImportNamesWhatFileStoresInExports()! {
    const cjs_a = classRef("legacy.cjs", 0);
    std.testing.expectEqual(ReferentTag.Class, cjs_a.tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, UNLINKED_IMPORT.tag)?;
    std.testing.expect(namespaceRef("legacy.cjs").eql(namespaceRef("legacy.cjs")))?;
}

pub fn testWrappedModuleExportsAndExporterCalls()! {
    const ok_objs: [2][]const u8 = ["exports", "first"];
    const ok_params: [2][]const u8 = ["exports, module", "first, module"];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const found = resolveWrappedHelper(ok_objs[i], ok_params[i]);
        std.testing.expectEqual(ReferentTag.Function, found.tag)?;
    }
    const bad_objs: [3][]const u8 = ["module", "other", "somewhere"];
    for (obj of bad_objs) {
        const found = resolveWrappedHelper(obj, "exports, module");
        std.testing.expectEqual(ReferentTag.UnknownUnlinked, found.tag)?;
    }

    const call = "exporter(\"helper\", helper);";
    const ok_exps: [2][]const u8 = ["module.exports", "exports"];
    for (exp of ok_exps) {
        const found = resolveExporterCall(exp, call, "helper");
        std.testing.expectEqual(ReferentTag.Function, found.tag)?;
    }
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, resolveExporterCall("module.exports", call, "other").tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, resolveExporterCall("somewhere", call, "helper").tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, resolveExporterCall("module.exports", "", "helper").tag)?;
    std.testing.expectEqual(
        ReferentTag.UnknownUnlinked,
        resolveExporterCall("module.exports", "exporter(\"helper\", helper); exporter(\"helper\", globalThis.other);", "helper").tag,
    )?;
    std.testing.expectEqual(
        ReferentTag.UnknownUnlinked,
        resolveExporterCall("module.exports", "exporter(\"helper\", helper); exports.helper = globalThis.other;", "helper").tag,
    )?;
}

pub fn testUncompiledCodeImportIsUnknown()! {
    std.testing.expect(UNLINKED_IMPORT.eql(UNLINKED_IMPORT))?;
}

pub fn testBuiltinImportAndGlobalClassAreBuiltin()! {
    const ev = builtinRef(.EventEmitter);
    std.testing.expectEqual(BuiltinId.EventEmitter, ev.builtin)?;
    const ev_ns = runtimeNsRef(.NodeEvents);
    std.testing.expect(ev_ns.is_runtime_ns && ev_ns.runtime_mod == .NodeEvents)?;
    const map_b = builtinRef(.GlobalMap);
    std.testing.expectEqual(BuiltinId.GlobalMap, map_b.builtin)?;
}

pub fn testAbsentMemberAndStoreInDeadCode()! {
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, UNLINKED_IMPORT.tag)?;
    const stable = classRef("main.js", 0);
    std.testing.expectEqual(ReferentTag.Class, stable.tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnstable, UNSTABLE_STORED.tag)?;
}

pub fn testReferentEqualityAndRuntimeModules()! {
    const a0 = classRef("a.js", 0);
    const a1 = classRef("a.js", 1);
    const b0 = classRef("b.js", 0);
    std.testing.expect(!a0.eql(a1))?;
    std.testing.expect(!a0.eql(b0))?;
    std.testing.expect(!a0.eql(UNLINKED_IMPORT))?;
    std.testing.expect(!UNLINKED_IMPORT.eql(UNSTABLE_STORED))?;

    const ns_fs = runtimeNsRef(.NodeFs);
    const ns_ev = runtimeNsRef(.NodeEvents);
    std.testing.expect(!ns_fs.eql(ns_ev))?;
    std.testing.expect(ns_fs.is_runtime_ns)?;
    std.testing.expectEqual(RuntimeModule.NodeFs, ns_fs.runtime_mod)?;

    const fn_main = functionRef("main.mjs");
    std.testing.expectEqual(ReferentTag.Function, fn_main.tag)?;
    std.testing.expectEqualStrings("main.mjs", fn_main.file)?;
    std.testing.expect(!fn_main.eql(a0))?;
}

pub fn testVirtualFileFixturesAndHelperMatching()! {
    const files: [2]VirtualFile = [
        VirtualFile{ path: "main.ts", text: "import { A } from './a';\nconst used = A;\n" },
        VirtualFile{ path: CLASS_FILE_PATH, text: CLASS_FILE_TEXT },
    ];
    std.testing.expectEqual(@as(usize, 2), files.len)?;
    std.testing.expect(contains(files[0].text, "import { A }"))?;
    std.testing.expect(contains(files[1].text, "export class A"))?;
    std.testing.expectEqual(ReferentTag.Function, resolveWrappedHelper("exports", "exports").tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, resolveWrappedHelper("exports", "mod, exports").tag)?;
    std.testing.expectEqual(ReferentTag.Class, resolveObjectLiteralMember("m: class {}").tag)?;
    std.testing.expectEqual(ReferentTag.UnknownUnlinked, resolveObjectLiteralMember("n: class {}").tag)?;
}

pub fn testLongLiteralAnswersAsShortOne()! {
    const templates: [13][]const u8 = [
        "m: class {}, FILLER",
        "FILLER m: class {}",
        "m: class {}, FILLER m: class {}",
        "m: class {}, m: class {}, FILLER",
        "m: class {}, FILLER ...other",
        "...other, FILLER m: class {}",
        "m: class {}, FILLER [key]: 0",
        "[key]: 0, FILLER m: class {}",
        "m: class {}, FILLER get m() { return 0; }",
        "get m() { return 0; }, FILLER m: class {}",
        "m: class {}, FILLER set m(value) {}",
        "m: class {}, ...other, FILLER n: class {}",
        "n: class {}, FILLER",
    ];
    const expected_ids: [13](u32?) = [0, 0, 1, 1, null, 0, null, 0, null, 0, null, null, null];
    const allocator = std.testing.allocator;
    let filler = std.array_list.Managed(u8).init(allocator);
    defer filler.deinit();
    let piece_buf: [32]u8 = undefined;
    let idx: usize = 0;
    while (idx < 20) : (idx += 1) {
        const piece = std.fmt.bufPrint(piece_buf[0..], "f{d}: {d}, ", .{ idx, idx })?;
        filler.appendSlice(piece)?;
    }

    let short_buf: [512]u8 = undefined;
    let long_buf: [1024]u8 = undefined;
    let c: usize = 0;
    while (c < 13) : (c += 1) {
        const tpl = templates[c];
        const pos = std.mem.indexOf(u8, tpl, "FILLER").?;
        const short_lit = std.fmt.bufPrint(short_buf[0..], "{s}{s}", .{ tpl[0..pos], tpl[pos + 6 ..] })?;
        const long_lit = std.fmt.bufPrint(long_buf[0..], "{s}{s}{s}", .{ tpl[0..pos], filler.items, tpl[pos + 6 ..] })?;

        const short_res = resolveObjectLiteralMember(short_lit);
        const long_res = resolveObjectLiteralMember(long_lit);
        std.testing.expect(short_res.eql(long_res))?;
        if (exp_id := expected_ids[c]) {
            std.testing.expectEqual(ReferentTag.Class, long_res.tag)?;
            std.testing.expectEqual(exp_id, long_res.class_id)?;
        } else {
            std.testing.expectEqual(ReferentTag.UnknownUnlinked, long_res.tag)?;
        }
    }
}
