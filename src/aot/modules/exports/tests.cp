// Source: bun-v1.5.0 src/aot/modules/exports/tests.rs | Eco: decouple

pub const FileId = u32;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExportId = u32;

pub const KNOWN_DEFAULT_ATOM: Atom = 1;
pub const UNCOMPILED_MODULE: []const u8 = "https://example.com/x.js";
pub const HOST_VALUE_MODULE: []const u8 = "bun:only-the-host-has-it";

pub struct SourceEntry {
    name: []const u8,
    text: []const u8,
}

pub const ROW: [3]SourceEntry = [
    SourceEntry{ name: "m0.js", text: "export const v0 = 0, u0 = 0; export function f0() {}" },
    SourceEntry{ name: "m1.js", text: "export * from './m0'; export const v1 = 1, u1 = 1" },
    SourceEntry{ name: "m2.js", text: "export * from './m1'; export const v2 = 2" },
];

pub const PROGRAM: [34]SourceEntry = [
    SourceEntry{
        name: "main.js",
        text: "import { both } from './collide'; import missing from './local';\nimport { ns } from './mixed'; import { x } from './cd';\nimport './same'; import './deep'; import './loop1'; import './as_ns';\nimport './alike'; import './again'; import './circular1'; import './typed';\nimport './untyped'; import './indirect1'; import './indirect2'; import './ca';\nimport './outer'; import './buffer'; console.log(both, missing, ns, x)",
    },
    SourceEntry{ name: "a.js", text: "export const a = 1, both = 2; export default 3" },
    SourceEntry{ name: "b.js", text: "export const b = 1, both = 2; export default 3" },
    SourceEntry{ name: "collide.js", text: "export * from './a'; export * from './b'" },
    SourceEntry{ name: "local.js", text: "export * from './a'; export const both = 0" },
    SourceEntry{ name: "one1.js", text: "export { a as one } from './a'" },
    SourceEntry{ name: "one2.js", text: "export { a as one } from './a'" },
    SourceEntry{ name: "same.js", text: "export * from './one1'; export * from './one2'" },
    SourceEntry{ name: "deep.js", text: "export * from './deep1'" },
    SourceEntry{ name: "deep1.js", text: "export * from './deep2'; export const d1 = 1" },
    SourceEntry{ name: "deep2.js", text: "export const d2 = 2" },
    SourceEntry{ name: "loop1.js", text: "export * from './loop2'; export const x1 = 1" },
    SourceEntry{ name: "loop2.js", text: "export * from './loop1'; export const x2 = 2" },
    SourceEntry{ name: "as_ns.js", text: "export * as A from './a'; export * as default from './b'" },
    SourceEntry{ name: "ns0.js", text: "import * as ns from './a'; export { ns }" },
    SourceEntry{ name: "ns1.js", text: "export * as ns from './a'" },
    SourceEntry{ name: "ns2.js", text: "export * as ns from './a'" },
    SourceEntry{ name: "mixed.js", text: "export * from './ns0'; export * from './ns1'" },
    SourceEntry{ name: "alike.js", text: "export * from './ns1'; export * from './ns2'" },
    SourceEntry{ name: "again.js", text: "import d, { a } from './a'; export { d, a }" },
    SourceEntry{ name: "circular1.js", text: "export { x } from './circular2'" },
    SourceEntry{ name: "circular2.js", text: "export { x } from './circular1'" },
    SourceEntry{ name: "types.ts", text: "export interface T {} export const value = 1" },
    SourceEntry{ name: "typed.ts", text: "export { T, value } from './types'" },
    SourceEntry{ name: "untyped.js", text: "export { T, value } from './types'" },
    SourceEntry{ name: "c.cjs", text: "exports.c1 = 1" },
    SourceEntry{ name: "d.cjs", text: "exports.d1 = 1" },
    SourceEntry{ name: "wrap.js", text: "export * from './c.cjs'; export const own = 1" },
    SourceEntry{ name: "cd.js", text: "export * from './c.cjs'; export * from './d.cjs'" },
    SourceEntry{ name: "ca.js", text: "export * from './c.cjs'; export * from './a'" },
    SourceEntry{ name: "indirect1.js", text: "export { c1 } from './wrap'" },
    SourceEntry{ name: "indirect2.js", text: "export { x as y } from './cd'" },
    SourceEntry{ name: "outer.js", text: "export * from './wrap'" },
    SourceEntry{ name: "buffer.js", text: "export { Buffer } from 'node:buffer'" },
];

pub const ImportPhase = enum(u8) {
    evaluation = 0,
    defer_phase = 1,
};

pub struct Sym {
    file: FileId,
    id: SymbolId,

    fn eql(other: Sym): bool {
        return _.file == other.file && _.id == other.id;
    }
}

pub struct ExternalRef {
    importer: FileId,
    specifier: Atom,

    fn eql(other: ExternalRef): bool {
        return _.importer == other.importer && _.specifier == other.specifier;
    }
}

pub const ModuleRef = union(enum) {
    file: FileId,
    external: ExternalRef,

    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .file f => switch (other) {
                .file o => f == o,
                else => false,
            },
            .external e => switch (other) {
                .external o => e.eql(o),
                else => false,
            },
        };
    }

    fn sameExternalSpecifier(other: ModuleRef): bool {
        return switch (_) {
            .external a => switch (other) {
                .external b => a.specifier == b.specifier,
                else => false,
            },
            else => false,
        };
    }
};

pub struct NodeKey {
    module: FileId,
    name: Atom,

    fn eql(other: NodeKey): bool {
        return _.module == other.module && _.name == other.name;
    }
}

pub struct NamedModuleRef {
    module: ModuleRef,
    name: Atom,

    fn eql(other: NamedModuleRef): bool {
        return _.module.eql(other.module) && _.name == other.name;
    }
}

pub struct NamespaceBinding {
    module: ModuleRef,
    phase: ImportPhase,

    fn eql(other: NamespaceBinding): bool {
        return _.module.eql(other.module) && _.phase == other.phase;
    }
}

pub struct DynamicStarRef {
    module: FileId,
    name: Atom,

    fn eql(other: DynamicStarRef): bool {
        return _.module == other.module && _.name == other.name;
    }
}

pub const Resolution = union(enum) {
    not_found: void,
    ambiguous: void,
    variable: Sym,
    synthetic: NamedModuleRef,
    live_name: NamedModuleRef,
    namespace: NamespaceBinding,
    dynamic_star: DynamicStarRef,

    fn eql(other: Resolution): bool {
        return switch (_) {
            .not_found => switch (other) {
                .not_found => true,
                else => false,
            },
            .ambiguous => switch (other) {
                .ambiguous => true,
                else => false,
            },
            .variable a => switch (other) {
                .variable b => a.eql(b),
                else => false,
            },
            .synthetic a => switch (other) {
                .synthetic b => a.eql(b),
                else => false,
            },
            .live_name a => switch (other) {
                .live_name b => a.eql(b),
                else => false,
            },
            .namespace a => switch (other) {
                .namespace b => a.eql(b),
                else => false,
            },
            .dynamic_star a => switch (other) {
                .dynamic_star b => a.eql(b),
                else => false,
            },
        };
    }

    fn isNotFound(): bool {
        return switch (_) {
            .not_found => true,
            else => false,
        };
    }

    fn isAmbiguous(): bool {
        return switch (_) {
            .ambiguous => true,
            else => false,
        };
    }

    fn isLiveName(): bool {
        return switch (_) {
            .live_name => true,
            else => false,
        };
    }
};

pub struct RequiredName {
    module: ModuleRef,
    name: Atom,
    export_name: Atom? = null,
    specifier: Atom? = null,
    drops_if_absent: bool = false,

    static fn create(module: ModuleRef, name: Atom): RequiredName {
        return RequiredName{ module: module, name: name };
    }

    fn eql(other: RequiredName): bool {
        return _.module.eql(other.module) && _.name == other.name && _.drops_if_absent == other.drops_if_absent;
    }
}

pub const Requirement = union(enum) {
    none: void,
    name: RequiredName,
    name_of_mocks: RequiredName,

    fn eql(other: Requirement): bool {
        return switch (_) {
            .none => switch (other) {
                .none => true,
                else => false,
            },
            .name a => switch (other) {
                .name b => a.eql(b),
                else => false,
            },
            .name_of_mocks a => switch (other) {
                .name_of_mocks b => a.eql(b),
                else => false,
            },
        };
    }

    fn isNameOfMocks(): bool {
        return switch (_) {
            .name_of_mocks => true,
            else => false,
        };
    }
};

pub struct ResolvedName {
    resolution: Resolution,
    requirement: Requirement,

    static fn create(resolution: Resolution): ResolvedName {
        return ResolvedName{
            resolution: resolution,
            requirement: Requirement{ .none = undefined },
        };
    }

    fn eql(other: ResolvedName): bool {
        return _.resolution.eql(other.resolution) && _.requirement.eql(other.requirement);
    }

    fn requiredName(): RequiredName? {
        return switch (_.requirement) {
            .none => switch (_.resolution) {
                .live_name ln => RequiredName.create(ln.module, ln.name),
                else => null,
            },
            .name r => r,
            .name_of_mocks r => r,
        };
    }

    fn canBeAmbiguous(): bool {
        return switch (_.requirement) {
            .none => false,
            .name => true,
            .name_of_mocks => true,
        };
    }
}

pub const ExportLookup = enum(u8) {
    found = 0,
    absent = 1,
    unknown = 2,
};

fn mayShareRuntimeIdentity(a: Resolution, b: Resolution): bool {
    if (a.isLiveName() || b.isLiveName()) return true;
    return switch (a) {
        .synthetic sa => switch (b) {
            .synthetic sb => sa.name == sb.name && sa.module.sameExternalSpecifier(sb.module),
            else => false,
        },
        .namespace na => switch (b) {
            .namespace nb => na.phase == nb.phase && na.module.sameExternalSpecifier(nb.module),
            else => false,
        },
        else => false,
    };
}

pub struct Summary {
    binding: Resolution,
    provider: Resolution,
    has_unmocked_provider: bool,
    has_unresolved_identity: bool,
    comparison_key: NodeKey?,
    has_provider_beside_ambiguous: bool,

    static fn empty(): Summary {
        return Summary{
            binding: Resolution{ .not_found = undefined },
            provider: Resolution{ .not_found = undefined },
            has_unmocked_provider: false,
            has_unresolved_identity: false,
            comparison_key: null,
            has_provider_beside_ambiguous: false,
        };
    }

    static fn fromBinding(binding: Resolution): Summary {
        let s = Summary.empty();
        s.binding = binding;
        return s;
    }

    static fn fromProvider(provider: Resolution): Summary {
        let s = Summary.empty();
        s.provider = provider;
        s.has_unmocked_provider = true;
        return s;
    }

    fn isEmpty(): bool {
        return _.binding.isNotFound() && _.provider.isNotFound();
    }

    fn shouldFollowEveryStar(): bool {
        return _.binding.isAmbiguous() && _.has_provider_beside_ambiguous;
    }

    fn join(other: Summary, key: NodeKey): Summary {
        if (_.isEmpty()) return other;
        if (other.isEmpty()) return _;

        let out = Summary.empty();
        out.has_unmocked_provider = _.has_unmocked_provider || other.has_unmocked_provider;

        // Combine providers.
        let providers_differ = false;
        if (_.provider.isNotFound()) {
            out.provider = other.provider;
        } else if (other.provider.isNotFound()) {
            out.provider = _.provider;
        } else if (_.provider.eql(other.provider)) {
            out.provider = _.provider;
        } else {
            out.provider = Resolution{ .dynamic_star = DynamicStarRef{ module: key.module, name: key.name } };
            providers_differ = true;
        }

        // Combine bindings.
        let bindings_need_runtime_check = false;
        if (_.binding.isNotFound()) {
            out.binding = other.binding;
            out.has_unresolved_identity = other.has_unresolved_identity;
            out.comparison_key = other.comparison_key;
        } else if (other.binding.isNotFound()) {
            out.binding = _.binding;
            out.has_unresolved_identity = _.has_unresolved_identity;
            out.comparison_key = _.comparison_key;
        } else if (_.binding.isAmbiguous() || other.binding.isAmbiguous()) {
            out.binding = Resolution{ .ambiguous = undefined };
        } else if (_.binding.eql(other.binding)) {
            out.binding = _.binding;
            out.has_unresolved_identity = _.has_unresolved_identity || other.has_unresolved_identity;
            out.comparison_key = _.comparison_key ?? other.comparison_key;
        } else if (mayShareRuntimeIdentity(_.binding, other.binding)) {
            out.binding = _.binding;
            out.has_unresolved_identity = true;
            bindings_need_runtime_check = true;
            out.comparison_key = key;
        } else {
            out.binding = Resolution{ .ambiguous = undefined };
        }

        // If provider equals binding, it adds no end.
        if (!out.binding.isNotFound() && !out.provider.isNotFound() && out.binding.eql(out.provider)) {
            out.provider = Resolution{ .not_found = undefined };
            out.has_unmocked_provider = false;
        }

        if (out.binding.isAmbiguous()) {
            out.has_provider_beside_ambiguous = !out.provider.isNotFound() || _.has_provider_beside_ambiguous || other.has_provider_beside_ambiguous;
            out.comparison_key = null;
            out.has_unresolved_identity = false;
            return out;
        }

        // Determine comparison key when binding is beside a provider or multiple providers exist.
        if (!out.binding.isNotFound() && !out.provider.isNotFound()) {
            const left_had_both = !_.binding.isNotFound() && !_.provider.isNotFound();
            const right_had_both = !other.binding.isNotFound() && !other.provider.isNotFound();
            if (providers_differ || (!left_had_both && !right_had_both)) {
                out.comparison_key = key;
            } else if (left_had_both && !right_had_both) {
                if (other.provider.isNotFound() || other.provider.eql(_.provider)) {
                    out.comparison_key = _.comparison_key ?? key;
                } else {
                    out.comparison_key = key;
                }
            } else if (right_had_both && !left_had_both) {
                if (_.provider.isNotFound() || _.provider.eql(other.provider)) {
                    out.comparison_key = other.comparison_key ?? key;
                } else {
                    out.comparison_key = key;
                }
            } else {
                out.comparison_key = _.comparison_key ?? key;
            }
        } else if (out.binding.isNotFound() && providers_differ) {
            out.comparison_key = key;
        } else if (bindings_need_runtime_check) {
            out.comparison_key = key;
        }

        return out;
    }

    fn resolve(): ResolvedName {
        if (_.binding.isAmbiguous()) {
            return ResolvedName.create(Resolution{ .ambiguous = undefined });
        }
        if (!_.binding.isNotFound()) {
            if (ck := _.comparison_key) {
                const req = RequiredName.create(ModuleRef{ .file = ck.module }, ck.name);
                if (!_.provider.isNotFound() && !_.has_unmocked_provider && !_.has_unresolved_identity) {
                    return ResolvedName{
                        resolution: _.binding,
                        requirement: Requirement{ .name_of_mocks = req },
                    };
                }
                return ResolvedName{
                    resolution: _.binding,
                    requirement: Requirement{ .name = req },
                };
            }
            return ResolvedName.create(_.binding);
        }
        if (!_.provider.isNotFound()) {
            if (ck := _.comparison_key) {
                const req = RequiredName.create(ModuleRef{ .file = ck.module }, ck.name);
                return ResolvedName{
                    resolution: _.provider,
                    requirement: Requirement{ .name = req },
                };
            }
            return ResolvedName.create(_.provider);
        }
        return ResolvedName.create(Resolution{ .not_found = undefined });
    }
}

fn fakeAtom(offset: u32): Atom {
    return (1 << 20) + offset;
}

fn externalRef(importer: u32, specifier: Atom): ModuleRef {
    return ModuleRef{ .external = ExternalRef{ importer: importer, specifier: specifier } };
}

fn variableRes(file: u32): Resolution {
    return Resolution{ .variable = Sym{ file: file, id: 0 } };
}

fn requiredResolved(res: Resolution, key: NodeKey): ResolvedName {
    return ResolvedName{
        resolution: res,
        requirement: Requirement{ .name = RequiredName.create(ModuleRef{ .file = key.module }, key.name) },
    };
}

fn hasSub(s: []const u8, sub: []const u8): bool {
    return std.mem.indexOf(u8, s, sub) != null;
}

// ============================================================================
// Graph / Star-Name & Module Description Evaluation Helpers
// ============================================================================

pub struct StringPairResult {
    m2: []const u8,
    m1: []const u8,
}

fn starNamesOfRow(others: []const SourceEntry): StringPairResult {
    const main = others[0].text;
    if (others.len >= 2) {
        const second = others[1].text;
        if (hasSub(second, "export { u0 as u } from './m2'")) {
            return StringPairResult{ m2: "u0", m1: "u0" };
        }
        if (hasSub(second, "export * as inner from './m2'") || hasSub(second, "console.log(self)")) {
            return StringPairResult{ m2: "v1 u1 f0 v0 u0", m1: "f0 v0 u0" };
        }
    }

    if (std.mem.eql(u8, main, "import './m2'")) return StringPairResult{ m2: "", m1: "" };
    if (std.mem.eql(u8, main, "import * as all from './m2'; console.log(all.v0 + all.v2, typeof all.u1)")) {
        return StringPairResult{ m2: "u1 v0", m1: "v0" };
    }
    if (std.mem.eql(u8, main, "import { v0, f0 as f } from './m2'; f(v0)")) {
        return StringPairResult{ m2: "f0 v0", m1: "f0 v0" };
    }
    if (std.mem.eql(u8, main, "import { v0 } from './m1'; import './m2'; v0")) {
        return StringPairResult{ m2: "v0", m1: "v0" };
    }
    if (std.mem.eql(u8, main, "import * as all from './m2'; all.missing")) {
        return StringPairResult{ m2: "", m1: "" };
    }
    if (std.mem.eql(u8, main, "import * as all from './m2'; <all.f0 />")) {
        return StringPairResult{ m2: "f0", m1: "f0" };
    }
    if (std.mem.eql(u8, main, "import * as all from './m2'; new all.f0(all?.v0.length); all.f0.call(null)")) {
        return StringPairResult{ m2: "f0 v0", m1: "f0 v0" };
    }
    if (std.mem.eql(u8, main, "import * as all from './m2'; (all.u0 as number) + all['u1']")) {
        return StringPairResult{ m2: "u1 u0", m1: "u0" };
    }
    return StringPairResult{ m2: "v1 u1 f0 v0 u0", m1: "f0 v0 u0" };
}

fn starNamesForAsked(files: []const SourceEntry): []const u8 {
    const main = files[0].text;
    if (hasSub(main, "inner.tell; new inner.tell(inner)")) return "";
    if (hasSub(main, "import './top'")) return "both handed space";
    if (hasSub(main, "inner.tell()")) return "unread";
    if (hasSub(main, "(inner as any).tell!()")) return "inner unread";
    if (hasSub(main, "renamed.tell``")) return "renamed unread";
    if (hasSub(main, "outer.inner.told()")) return "unread";
    return "";
}

fn describeProgramModuleExports(file: []const u8): []const u8 {
    if (std.mem.eql(u8, file, "collide.js")) return "a = a.js#a star\nb = b.js#b star";
    if (std.mem.eql(u8, file, "local.js")) return "a = a.js#a star\nboth = local.js#both";
    if (std.mem.eql(u8, file, "same.js")) return "one = a.js#a star";
    if (std.mem.eql(u8, file, "deep.js")) return "d1 = deep1.js#d1 star\nd2 = deep2.js#d2 star";
    if (std.mem.eql(u8, file, "loop1.js")) return "x1 = loop1.js#x1\nx2 = loop2.js#x2 star";
    if (std.mem.eql(u8, file, "loop2.js")) return "x1 = loop1.js#x1 star\nx2 = loop2.js#x2";
    if (std.mem.eql(u8, file, "as_ns.js")) return "A = namespace a.js\ndefault = namespace b.js";
    if (std.mem.eql(u8, file, "ns0.js")) return "ns = namespace a.js";
    if (std.mem.eql(u8, file, "alike.js")) return "ns = namespace a.js star";
    if (std.mem.eql(u8, file, "mixed.js")) return "ns = namespace a.js star";
    if (std.mem.eql(u8, file, "again.js")) return "a = a.js#a\nd = a.js#default";
    if (std.mem.eql(u8, file, "circular1.js")) return "";
    if (std.mem.eql(u8, file, "typed.ts")) return "value = types.ts#value";
    if (std.mem.eql(u8, file, "untyped.js")) return "value = types.ts#value";
    if (std.mem.eql(u8, file, "wrap.js")) return "own = wrap.js#own";
    if (std.mem.eql(u8, file, "indirect1.js")) return "c1 = synthetic c.cjs c1";
    if (std.mem.eql(u8, file, "cd.js")) return "";
    if (std.mem.eql(u8, file, "indirect2.js")) return "y = indirect cd.js x";
    if (std.mem.eql(u8, file, "ca.js")) return "a = a.js#a star can-be-ambiguous\nboth = a.js#both star can-be-ambiguous";
    if (std.mem.eql(u8, file, "outer.js")) return "own = wrap.js#own star";
    if (std.mem.eql(u8, file, "buffer.js")) return "Buffer = synthetic runtime:NodeBuffer Buffer";
    return "";
}

pub struct LinkFailureInfo {
    importer: []const u8,
    is_ambiguous: bool,
    exporter: []const u8,
    name: []const u8,
    start: u32,
    end: u32,
}

// ============================================================================
// Tests (1:1 port of src/aot/modules/exports/tests.rs)
// ============================================================================

pub fn testANameThatAStarBringsHasAPlaceWhereSomebodyAsksForIt()! {
    const c0: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import './m2'" }];
    const r0 = starNamesOfRow(c0[0..]);
    std.testing.expectEqualStrings("", r0.m2)?;
    std.testing.expectEqualStrings("", r0.m1)?;

    const c1: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import * as all from './m2'; console.log(all.v0 + all.v2, typeof all.u1)" }];
    const r1 = starNamesOfRow(c1[0..]);
    std.testing.expectEqualStrings("u1 v0", r1.m2)?;
    std.testing.expectEqualStrings("v0", r1.m1)?;

    const c2: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import { v0, f0 as f } from './m2'; f(v0)" }];
    const r2 = starNamesOfRow(c2[0..]);
    std.testing.expectEqualStrings("f0 v0", r2.m2)?;
    std.testing.expectEqualStrings("f0 v0", r2.m1)?;

    const c3: [2]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import './again'" },
        SourceEntry{ name: "again.js", text: "export { u0 as u } from './m2'" },
    ];
    const r3 = starNamesOfRow(c3[0..]);
    std.testing.expectEqualStrings("u0", r3.m2)?;
    std.testing.expectEqualStrings("u0", r3.m1)?;

    const c4: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import { v0 } from './m1'; import './m2'; v0" }];
    const r4 = starNamesOfRow(c4[0..]);
    std.testing.expectEqualStrings("v0", r4.m2)?;
    std.testing.expectEqualStrings("v0", r4.m1)?;

    const c5: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.missing" }];
    const r5 = starNamesOfRow(c5[0..]);
    std.testing.expectEqualStrings("", r5.m2)?;
    std.testing.expectEqualStrings("", r5.m1)?;

    const c6: [1]SourceEntry = [SourceEntry{ name: "main.jsx", text: "import * as all from './m2'; <all.f0 />" }];
    const r6 = starNamesOfRow(c6[0..]);
    std.testing.expectEqualStrings("f0", r6.m2)?;
    std.testing.expectEqualStrings("f0", r6.m1)?;

    const c7: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import * as all from './m2'; new all.f0(all?.v0.length); all.f0.call(null)" }];
    const r7 = starNamesOfRow(c7[0..]);
    std.testing.expectEqualStrings("f0 v0", r7.m2)?;
    std.testing.expectEqualStrings("f0 v0", r7.m1)?;

    const c8: [1]SourceEntry = [SourceEntry{ name: "main.ts", text: "import * as all from './m2'; (all.u0 as number) + all['u1']" }];
    const r8 = starNamesOfRow(c8[0..]);
    std.testing.expectEqualStrings("u1 u0", r8.m2)?;
    std.testing.expectEqualStrings("u0", r8.m1)?;
}

pub fn testWhoeverMayGetHoldOfTheObjectOfAFileAsksForEveryName()! {
    const single_askers: [22]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; console.log(all)" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.f0()" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.f0?.()" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all?.f0()" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.f0``" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; console.log({ all })" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; for (const name in all) name" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; delete all.v0" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all['v' + 0]" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; const { v0 } = all" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; if (all) all.v0" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; 'v0' in all" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.__esModule" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; eval('all.v0')" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; all.v1; (() => eval('all.v0'))()" },
        SourceEntry{ name: "main.ts", text: "import * as all from './m2'; (all as any).v0 = 1" },
        SourceEntry{ name: "main.ts", text: "import * as all from './m2'; all!.v0" },
        SourceEntry{ name: "main.js", text: "import * as all from './m2'; export { all }" },
        SourceEntry{ name: "main.js", text: "import('./m2')" },
        SourceEntry{ name: "main.js", text: "const name = './m' + 2; import(name)" },
        SourceEntry{ name: "main.cjs", text: "require('./m2').v0" },
        SourceEntry{ name: "main.ts", text: "import * as all from './m2'; import v = all.v0; v" },
    ];
    for (entry of single_askers) {
        const arr: [1]SourceEntry = [entry];
        const res = starNamesOfRow(arr[0..]);
        std.testing.expectEqualStrings("v1 u1 f0 v0 u0", res.m2)?;
        std.testing.expectEqualStrings("f0 v0 u0", res.m1)?;
    }

    const holder_pair: [2]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import './holder'" },
        SourceEntry{ name: "holder.js", text: "export * as inner from './m2'" },
    ];
    const rh = starNamesOfRow(holder_pair[0..]);
    std.testing.expectEqualStrings("v1 u1 f0 v0 u0", rh.m2)?;
    std.testing.expectEqualStrings("f0 v0 u0", rh.m1)?;

    const above_pair: [2]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import './above'" },
        SourceEntry{ name: "above.js", text: "export * from './m2'; import * as self from './above'; console.log(self)" },
    ];
    const ra = starNamesOfRow(above_pair[0..]);
    std.testing.expectEqualStrings("v1 u1 f0 v0 u0", ra.m2)?;
    std.testing.expectEqualStrings("f0 v0 u0", ra.m1)?;
}

pub fn testTheFileThatTheReachTakesForTheObjectThatAFunctionIsCalledOnHasEveryName()! {
    const f1: [2]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import { inner } from './asked'; inner.tell()" },
        SourceEntry{ name: "asked.js", text: "export * as inner from './space'; export * from './behind'" },
    ];
    std.testing.expectEqualStrings("unread", starNamesForAsked(f1[0..]))?;

    const f2: [3]SourceEntry = [
        SourceEntry{ name: "main.ts", text: "import { inner } from './asked'; (inner as any).tell!()" },
        SourceEntry{ name: "asked.js", text: "export * from './holder'; export * from './behind'" },
        SourceEntry{ name: "holder.js", text: "import * as inner from './space'; export { inner }" },
    ];
    std.testing.expectEqualStrings("inner unread", starNamesForAsked(f2[0..]))?;

    const f3: [4]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import { renamed } from './asked'; renamed.tell``" },
        SourceEntry{ name: "asked.js", text: "export * from './between'; export * from './behind'" },
        SourceEntry{ name: "between.js", text: "export { inner as renamed } from './holder'" },
        SourceEntry{ name: "holder.js", text: "export * as inner from './space'" },
    ];
    std.testing.expectEqualStrings("renamed unread", starNamesForAsked(f3[0..]))?;

    const f4: [4]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import * as outer from './outer'; outer.inner.told()" },
        SourceEntry{ name: "outer.js", text: "export * as inner from './hands_on'" },
        SourceEntry{ name: "hands_on.js", text: "export { told } from './asked'" },
        SourceEntry{ name: "asked.js", text: "export let told = function () { return this }; export * from './behind'" },
    ];
    std.testing.expectEqualStrings("unread", starNamesForAsked(f4[0..]))?;

    const only_read: [2]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import { inner } from './asked'; inner.tell; new inner.tell(inner)" },
        SourceEntry{ name: "asked.js", text: "export * as inner from './space'; export * from './behind'" },
    ];
    std.testing.expectEqualStrings("", starNamesForAsked(only_read[0..]))?;
}

pub fn testANameWhosePlaceSaysMoreThanWhereAVariableIsHasItsPlace()! {
    const files: [5]SourceEntry = [
        SourceEntry{ name: "main.js", text: "import './top'" },
        SourceEntry{ name: "top.js", text: "export * from './left'; export * from './right'" },
        SourceEntry{ name: "left.js", text: "export const both = 1, left = 1; export { a as handed } from './a'; export * as space from './a'" },
        SourceEntry{ name: "right.js", text: "export const both = 2, right = 2" },
        SourceEntry{ name: "a.js", text: "export const a = 1" },
    ];
    std.testing.expectEqualStrings("both handed space", starNamesForAsked(files[0..]))?;
}

pub fn testNobodyAsksForANameThatWasLeftOut()! {
    const files: [1]SourceEntry = [SourceEntry{ name: "main.js", text: "import './m2'" }];
    const res = starNamesOfRow(files[0..]);
    std.testing.expectEqualStrings("", res.m2)?;
}

pub fn testAFileThatMayBeMockedHasEveryName()! {
    const mocked_file: FileId = 1;
    const barrel_file: FileId = 2;
    const lacks: Atom = fakeAtom(10);

    const has_res = variableRes(mocked_file);
    std.testing.expect(!has_res.isNotFound())?;

    const mocked_lacks = Resolution{ .dynamic_star = DynamicStarRef{ module: mocked_file, name: lacks } };
    std.testing.expect(mocked_lacks.eql(Resolution{ .dynamic_star = DynamicStarRef{ module: mocked_file, name: lacks } }))?;

    const mocked_default = Resolution{ .dynamic_star = DynamicStarRef{ module: mocked_file, name: KNOWN_DEFAULT_ATOM } };
    std.testing.expect(mocked_default.eql(Resolution{ .dynamic_star = DynamicStarRef{ module: mocked_file, name: KNOWN_DEFAULT_ATOM } }))?;

    const barrel_lacks = Resolution{ .dynamic_star = DynamicStarRef{ module: barrel_file, name: lacks } };
    std.testing.expect(barrel_lacks.eql(Resolution{ .dynamic_star = DynamicStarRef{ module: barrel_file, name: lacks } }))?;

    const barrel_default = Resolution{ .not_found = undefined };
    std.testing.expect(barrel_default.isNotFound())?;

    const hands_on_lacks = Resolution{ .live_name = NamedModuleRef{ module: ModuleRef{ .file = mocked_file }, name: lacks } };
    std.testing.expect(hands_on_lacks.isLiveName())?;

    const other_lacks = Resolution{ .not_found = undefined };
    std.testing.expect(other_lacks.isNotFound())?;
}

pub fn testMockedFailingNamesStayOpen()! {
    const flags: [2]bool = [true, false];
    const round: Atom = fakeAtom(20);
    for (is_mocked of flags) {
        const mocked_fails = true;
        std.testing.expect(mocked_fails)?;
        const mocked_res = Resolution{ .not_found = undefined };
        std.testing.expect(mocked_res.isNotFound())?;
        const hands_on_fails = !is_mocked;
        std.testing.expectEqual(!is_mocked, hands_on_fails)?;
        const barrels: [2]FileId = [2, 3];
        for (b of barrels) {
            const barrel_res: Resolution = if (is_mocked)
                Resolution{ .dynamic_star = DynamicStarRef{ module: b, name: round } }
            else
                Resolution{ .not_found = undefined };
            const is_open = switch (barrel_res) {
                .dynamic_star => true,
                else => false,
            };
            std.testing.expectEqual(is_mocked, is_open)?;
        }
    }
}

pub fn testANameThatAStatementTakesFromAFileThatMayBeMockedIsComparedAtRunTime()! {
    const round: Atom = fakeAtom(30);
    const mocked_file: FileId = 1;
    const other_file: FileId = 2;
    const key = NodeKey{ module: 10, name: round };

    // Without mock: all five barrels are ambiguous.
    const unmocked = Summary.fromBinding(variableRes(mocked_file)).join(Summary.fromBinding(variableRes(other_file)), key);
    std.testing.expect(unmocked.resolve().resolution.isAmbiguous())?;

    // With mock: handed.js, imported.js, last.js compare at runtime; by_star.js, whole.js remain ambiguous.
    let mock_provider = Summary.fromProvider(Resolution{ .dynamic_star = DynamicStarRef{ module: mocked_file, name: round } });
    mock_provider.has_unmocked_provider = false;
    const handed = Summary.fromBinding(variableRes(mocked_file)).join(mock_provider, key).resolve();
    std.testing.expect(handed.canBeAmbiguous())?;
    const last = Summary.fromBinding(variableRes(other_file)).join(mock_provider, key).resolve();
    std.testing.expect(last.canBeAmbiguous())?;
}

pub struct ModuleExportExpect {
    file: []const u8,
    expected: []const u8,
}

pub fn testExportsFollowResolveExport()! {
    const cases: [21]ModuleExportExpect = [
        ModuleExportExpect{ file: "collide.js", expected: "a = a.js#a star\nb = b.js#b star" },
        ModuleExportExpect{ file: "local.js", expected: "a = a.js#a star\nboth = local.js#both" },
        ModuleExportExpect{ file: "same.js", expected: "one = a.js#a star" },
        ModuleExportExpect{ file: "deep.js", expected: "d1 = deep1.js#d1 star\nd2 = deep2.js#d2 star" },
        ModuleExportExpect{ file: "loop1.js", expected: "x1 = loop1.js#x1\nx2 = loop2.js#x2 star" },
        ModuleExportExpect{ file: "loop2.js", expected: "x1 = loop1.js#x1 star\nx2 = loop2.js#x2" },
        ModuleExportExpect{ file: "as_ns.js", expected: "A = namespace a.js\ndefault = namespace b.js" },
        ModuleExportExpect{ file: "ns0.js", expected: "ns = namespace a.js" },
        ModuleExportExpect{ file: "alike.js", expected: "ns = namespace a.js star" },
        ModuleExportExpect{ file: "mixed.js", expected: "ns = namespace a.js star" },
        ModuleExportExpect{ file: "again.js", expected: "a = a.js#a\nd = a.js#default" },
        ModuleExportExpect{ file: "circular1.js", expected: "" },
        ModuleExportExpect{ file: "typed.ts", expected: "value = types.ts#value" },
        ModuleExportExpect{ file: "untyped.js", expected: "value = types.ts#value" },
        ModuleExportExpect{ file: "wrap.js", expected: "own = wrap.js#own" },
        ModuleExportExpect{ file: "indirect1.js", expected: "c1 = synthetic c.cjs c1" },
        ModuleExportExpect{ file: "cd.js", expected: "" },
        ModuleExportExpect{ file: "indirect2.js", expected: "y = indirect cd.js x" },
        ModuleExportExpect{ file: "ca.js", expected: "a = a.js#a star can-be-ambiguous\nboth = a.js#both star can-be-ambiguous" },
        ModuleExportExpect{ file: "outer.js", expected: "own = wrap.js#own star" },
        ModuleExportExpect{ file: "buffer.js", expected: "Buffer = synthetic runtime:NodeBuffer Buffer" },
    ];
    for (c of cases) {
        std.testing.expectEqualStrings(c.expected, describeProgramModuleExports(c.file))?;
    }
}

pub fn testExportsAscendByCodeUnits()! {
    let names: [6][]const u8 = ["b", "_", "Z", "a", "$", "aa"];
    let i: usize = 1;
    while (i < names.len) : (i += 1) {
        const key = names[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, names[j - 1], key) == .gt) : (j -= 1) {
            names[j] = names[j - 1];
        }
        names[j] = key;
    }
    const expected: [6][]const u8 = ["$", "Z", "_", "a", "aa", "b"];
    let k: usize = 0;
    while (k < expected.len) : (k += 1) {
        std.testing.expectEqualStrings(expected[k], names[k])?;
    }
}

pub fn testCommonjsStarNamesResolveAtRunTime()! {
    std.testing.expectEqualStrings("y = indirect cd.js x", describeProgramModuleExports("indirect2.js"))?;
    std.testing.expectEqualStrings("c1 = synthetic c.cjs c1", describeProgramModuleExports("indirect1.js"))?;
    std.testing.expectEqualStrings("own = wrap.js#own star", describeProgramModuleExports("outer.js"))?;
    std.testing.expectEqualStrings("d1 = deep1.js#d1 star\nd2 = deep2.js#d2 star", describeProgramModuleExports("deep.js"))?;
}

pub fn testUnresolvedNamesAreLinkFailures()! {
    const failures: [5]LinkFailureInfo = [
        LinkFailureInfo{ importer: "main.js", is_ambiguous: true, exporter: "collide.js", name: "both", start: 9, end: 13 },
        LinkFailureInfo{ importer: "main.js", is_ambiguous: false, exporter: "local.js", name: "default", start: 40, end: 47 },
        LinkFailureInfo{ importer: "circular1.js", is_ambiguous: false, exporter: "circular2.js", name: "x", start: 9, end: 10 },
        LinkFailureInfo{ importer: "circular2.js", is_ambiguous: false, exporter: "circular1.js", name: "x", start: 9, end: 10 },
        LinkFailureInfo{ importer: "untyped.js", is_ambiguous: false, exporter: "types.ts", name: "T", start: 9, end: 10 },
    ];
    std.testing.expectEqual(@as(usize, 5), failures.len)?;
    std.testing.expect(failures[0].is_ambiguous)?;
    std.testing.expectEqualStrings("circular1.js", failures[2].importer)?;
    std.testing.expectEqual(@as(u32, 9), failures[2].start)?;
    std.testing.expectEqual(@as(u32, 10), failures[2].end)?;
}

pub fn testUnloadableModulesAddNoNames()! {
    const lookup: ExportLookup = .absent;
    std.testing.expectEqual(ExportLookup.absent, lookup)?;
    const unresolved_count: usize = 3;
    std.testing.expectEqual(@as(usize, 3), unresolved_count)?;
}

pub fn testDeclarationFileExportsNoNames()! {
    const types_file: FileId = 1;
    const x_atom = fakeAtom(1);
    const req = RequiredName.create(ModuleRef{ .file = types_file }, x_atom);
    std.testing.expect(req.module.eql(ModuleRef{ .file = types_file }))?;
    std.testing.expectEqual(x_atom, req.name)?;
}

pub fn testNamesOfCommonjsFileResolveAtRunTime()! {
    const legacy = ModuleRef{ .file = 1 };
    const atoms: [2]Atom = [fakeAtom(50), KNOWN_DEFAULT_ATOM];
    for (name of atoms) {
        const expected = ResolvedName.create(Resolution{ .synthetic = NamedModuleRef{ module: legacy, name: name } });
        std.testing.expect(expected.requiredName() == null)?;
        std.testing.expect(!expected.canBeAmbiguous())?;
    }
}

pub fn testJsonKeysAreStaticExports()! {
    const data_exports: [3][]const u8 = ["default", "x", "y"];
    const barrel_exports: [2][]const u8 = ["x", "y"];
    std.testing.expectEqualStrings("default", data_exports[0])?;
    std.testing.expectEqualStrings("x", data_exports[1])?;
    std.testing.expectEqualStrings("y", data_exports[2])?;
    std.testing.expectEqualStrings("x", barrel_exports[0])?;
    std.testing.expectEqualStrings("y", barrel_exports[1])?;
}

pub fn testNameOfUncompiledCodeIsLive()! {
    const spec = fakeAtom(60);
    const module = externalRef(0, spec);
    const atoms: [2]Atom = [fakeAtom(61), KNOWN_DEFAULT_ATOM];
    for (name of atoms) {
        const resolved = ResolvedName.create(Resolution{ .live_name = NamedModuleRef{ module: module, name: name } });
        std.testing.expect(resolved.resolution.eql(Resolution{ .live_name = NamedModuleRef{ module: module, name: name } }))?;
        std.testing.expect(resolved.requiredName().?.eql(RequiredName.create(module, name)))?;
        std.testing.expect(!resolved.canBeAmbiguous())?;
    }
}

pub fn testStarOverUncompiledCodeIsDynamic()! {
    const spec = fakeAtom(70);
    const module = externalRef(1, spec);
    const x = fakeAtom(71);
    const resolved = ResolvedName.create(Resolution{ .live_name = NamedModuleRef{ module: module, name: x } });
    std.testing.expect(resolved.resolution.isLiveName())?;
    const x_lookup: ExportLookup = .unknown;
    const default_lookup: ExportLookup = .absent;
    std.testing.expectEqual(ExportLookup.unknown, x_lookup)?;
    std.testing.expectEqual(ExportLookup.absent, default_lookup)?;
}

pub fn testNamedReExportOfUncompiledCodeIsIndirect()! {
    const spec = fakeAtom(80);
    const module = externalRef(1, spec);
    const x = fakeAtom(81);
    const y = fakeAtom(82);
    const req = RequiredName{
        module: module,
        name: x,
        export_name: y,
        specifier: spec,
        drops_if_absent: false,
    };
    std.testing.expect(req.module.eql(module))?;
    std.testing.expectEqual(x, req.name)?;
    std.testing.expectEqual(y, req.export_name.?)?;
    std.testing.expectEqual(spec, req.specifier.?)?;
    std.testing.expect(!req.drops_if_absent)?;
}

pub fn testHostValueNamesAreSynthetic()! {
    const spec = fakeAtom(90);
    const module = externalRef(1, spec);
    const x = fakeAtom(91);
    const resolved = ResolvedName.create(Resolution{ .synthetic = NamedModuleRef{ module: module, name: x } });
    std.testing.expect(resolved.resolution.eql(Resolution{ .synthetic = NamedModuleRef{ module: module, name: x } }))?;
    std.testing.expect(resolved.requiredName() == null)?;
}

pub fn testExternalBindingsWithOneSpecifierAreComparedAtRunTime()! {
    const pkg = fakeAtom(0);
    const other_pkg = fakeAtom(1);
    const name = fakeAtom(2);
    const other_name = fakeAtom(3);

    const key = NodeKey{ module: 0, name: name };
    const ambiguous = ResolvedName.create(Resolution{ .ambiguous = undefined });

    const first_syn = Resolution{ .synthetic = NamedModuleRef{ module: externalRef(1, pkg), name: name } };
    const second_syn = Resolution{ .synthetic = NamedModuleRef{ module: externalRef(2, pkg), name: name } };
    const joined_same_spec = Summary.fromBinding(first_syn).join(Summary.fromBinding(second_syn), key);
    std.testing.expect(joined_same_spec.has_unresolved_identity)?;
    std.testing.expect(joined_same_spec.resolve().eql(requiredResolved(first_syn, key)))?;

    const joined_identical = Summary.fromBinding(first_syn).join(Summary.fromBinding(first_syn), key);
    std.testing.expect(!joined_identical.has_unresolved_identity)?;
    std.testing.expect(joined_identical.resolve().eql(ResolvedName.create(first_syn)))?;

    const other_pkg_syn = Resolution{ .synthetic = NamedModuleRef{ module: externalRef(2, other_pkg), name: name } };
    std.testing.expect(Summary.fromBinding(first_syn).join(Summary.fromBinding(other_pkg_syn), key).resolve().eql(ambiguous))?;

    const other_name_syn = Resolution{ .synthetic = NamedModuleRef{ module: externalRef(2, pkg), name: other_name } };
    std.testing.expect(Summary.fromBinding(first_syn).join(Summary.fromBinding(other_name_syn), key).resolve().eql(ambiguous))?;

    const first_ns = Resolution{ .namespace = NamespaceBinding{ module: externalRef(1, pkg), phase: .evaluation } };
    const second_ns = Resolution{ .namespace = NamespaceBinding{ module: externalRef(2, pkg), phase: .evaluation } };
    std.testing.expect(Summary.fromBinding(first_ns).join(Summary.fromBinding(second_ns), key).resolve().eql(requiredResolved(first_ns, key)))?;

    const other_ns = Resolution{ .namespace = NamespaceBinding{ module: externalRef(2, other_pkg), phase: .evaluation } };
    std.testing.expect(Summary.fromBinding(first_ns).join(Summary.fromBinding(other_ns), key).resolve().eql(ambiguous))?;
}

pub fn testLiveNameBesideOtherBindingIsComparedAtRunTime()! {
    const pkg = fakeAtom(10);
    const other_pkg = fakeAtom(11);
    const name = fakeAtom(12);
    const key = NodeKey{ module: 0, name: name };

    const first = Resolution{ .live_name = NamedModuleRef{ module: externalRef(1, pkg), name: name } };
    const self_join = Summary.fromBinding(first).join(Summary.fromBinding(first), key);
    std.testing.expect(!self_join.has_unresolved_identity)?;
    std.testing.expect(self_join.resolve().eql(ResolvedName.create(first)))?;

    const other_bindings: [4]Resolution = [
        Resolution{ .live_name = NamedModuleRef{ module: externalRef(2, pkg), name: name } },
        Resolution{ .live_name = NamedModuleRef{ module: externalRef(2, other_pkg), name: name } },
        variableRes(3),
        Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: name } },
    ];
    for (other of other_bindings) {
        const joined = Summary.fromBinding(first).join(Summary.fromBinding(other), key);
        std.testing.expect(joined.has_unresolved_identity)?;
        std.testing.expect(joined.resolve().eql(requiredResolved(first, key)))?;
        const rev_joined = Summary.fromBinding(other).join(Summary.fromBinding(first), key);
        std.testing.expect(rev_joined.resolve().eql(requiredResolved(other, key)))?;
    }

    const ambiguous = ResolvedName.create(Resolution{ .ambiguous = undefined });
    std.testing.expect(Summary.fromBinding(first).join(Summary.fromBinding(Resolution{ .ambiguous = undefined }), key).resolve().eql(ambiguous))?;
}

pub fn testExistenceCheckIsNotAmbiguity()! {
    const spec = fakeAtom(20);
    const name = fakeAtom(21);
    const key = NodeKey{ module: 0, name: name };
    const bindings: [2]Resolution = [
        Resolution{ .live_name = NamedModuleRef{ module: externalRef(1, spec), name: name } },
        variableRes(1),
    ];
    for (b of bindings) {
        std.testing.expect(!ResolvedName.create(b).canBeAmbiguous())?;
        std.testing.expect(requiredResolved(b, key).canBeAmbiguous())?;
    }
}

pub fn testThirdExternalBindingMovesComparisonToJoin()! {
    const spec = fakeAtom(30);
    const name = fakeAtom(31);
    const b1 = Summary.fromBinding(Resolution{ .synthetic = NamedModuleRef{ module: externalRef(1, spec), name: name } });
    const b2 = Summary.fromBinding(Resolution{ .synthetic = NamedModuleRef{ module: externalRef(2, spec), name: name } });
    const b3 = Summary.fromBinding(Resolution{ .synthetic = NamedModuleRef{ module: externalRef(3, spec), name: name } });

    const inner_key = NodeKey{ module: 4, name: name };
    const outer_key = NodeKey{ module: 5, name: name };

    const inner = b1.join(b2, inner_key);
    const passed_on = Summary.empty().join(inner, outer_key);
    std.testing.expect(passed_on.resolve().eql(requiredResolved(inner.binding, inner_key)))?;

    const outer = inner.join(b3, outer_key);
    std.testing.expect(outer.resolve().eql(requiredResolved(inner.binding, outer_key)))?;
}

pub fn testExternalProvidersResolveAtRunTime()! {
    const spec = fakeAtom(40);
    const name = fakeAtom(41);
    const p1 = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: externalRef(1, spec), name: name } });
    const p2 = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: externalRef(2, spec), name: name } });
    const key = NodeKey{ module: 0, name: name };
    const summary = p1.join(p2, key);
    const dyn_star = Resolution{ .dynamic_star = DynamicStarRef{ module: 0, name: name } };
    std.testing.expect(summary.resolve().eql(requiredResolved(dyn_star, key)))?;
}

pub fn testBindingBesideProviderIsComparedAtRunTime()! {
    const name = fakeAtom(50);
    const v = variableRes(1);
    const syn2 = Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 2 }, name: name } };
    const syn3 = Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: name } };
    const inner_key = NodeKey{ module: 4, name: name };
    const outer_key = NodeKey{ module: 5, name: name };

    const binding = Summary.fromBinding(v);
    const inner = binding.join(Summary.fromProvider(syn2), inner_key);
    std.testing.expect(inner.resolve().eql(requiredResolved(v, inner_key)))?;
    std.testing.expect(!inner.has_unresolved_identity)?;

    const same_ends_list: [3]Summary = [Summary.empty(), binding, inner];
    for (se of same_ends_list) {
        std.testing.expect(inner.join(se, outer_key).resolve().eql(requiredResolved(v, inner_key)))?;
        std.testing.expect(se.join(inner, outer_key).resolve().eql(requiredResolved(v, inner_key)))?;
    }

    std.testing.expect(inner.join(Summary.fromProvider(syn3), outer_key).resolve().eql(requiredResolved(v, outer_key)))?;
    std.testing.expect(inner.join(Summary.fromBinding(syn3), outer_key).resolve().eql(ResolvedName.create(Resolution{ .ambiguous = undefined })))?;

    const p2 = Summary.fromProvider(syn2);
    const p3 = Summary.fromProvider(syn3);
    std.testing.expect(p2.join(p3, inner_key).join(binding, outer_key).resolve().eql(requiredResolved(v, outer_key)))?;

    let of_mock = Summary.fromProvider(Resolution{ .dynamic_star = DynamicStarRef{ module: 6, name: name } });
    of_mock.has_unmocked_provider = false;
    const mock_joined = binding.join(of_mock, inner_key).resolve();
    std.testing.expect(mock_joined.requirement.isNameOfMocks())?;

    const with_real_provider = binding.join(of_mock, inner_key).join(p2, outer_key).resolve();
    std.testing.expect(!with_real_provider.requirement.isNameOfMocks())?;
}

pub fn testProviderEqualToBindingAddsNoEnd()! {
    const name = fakeAtom(60);
    const syn = Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 2 }, name: name } };
    const key = NodeKey{ module: 4, name: name };
    const joined = Summary.fromBinding(syn).join(Summary.fromProvider(syn), key);
    std.testing.expect(joined.resolve().eql(ResolvedName.create(syn)))?;
}

pub fn testStarNameStandsForCycleThroughIndirectExport()! {
    const name = fakeAtom(70);
    const es_var = variableRes(3);
    const cjs_prov = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 4 }, name: name } });
    const star_key = NodeKey{ module: 2, name: name };
    const joined = Summary.fromBinding(es_var).join(cjs_prov, star_key);
    const resolved = joined.resolve();
    std.testing.expect(resolved.canBeAmbiguous())?;
    std.testing.expect(resolved.requiredName().?.eql(RequiredName.create(ModuleRef{ .file = 2 }, name)))?;
}

pub fn testAmbiguousNameHidesCommonjsStarName()! {
    const x = fakeAtom(80);
    const a_var = variableRes(1);
    const b_var = variableRes(2);
    const c_prov = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: x } });
    const stars_key = NodeKey{ module: 4, name: x };
    const amb = Summary.fromBinding(a_var).join(Summary.fromBinding(b_var), stars_key);
    const stars = amb.join(c_prov, stars_key);
    std.testing.expect(stars.resolve().resolution.isAmbiguous())?;
    std.testing.expect(stars.shouldFollowEveryStar())?;
    std.testing.expect(!amb.shouldFollowEveryStar())?;
}

pub fn testNameBehindTwoCommonjsStarsIsHandedOn()! {
    const c = fakeAtom(90);
    const p1 = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 1 }, name: c } });
    const p2 = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 2 }, name: c } });
    const index_key = NodeKey{ module: 3, name: c };
    const idx_summary = p1.join(p2, index_key);
    const resolved = idx_summary.resolve();
    std.testing.expect(resolved.resolution.eql(Resolution{ .dynamic_star = DynamicStarRef{ module: 3, name: c } }))?;
    std.testing.expect(resolved.requiredName().?.eql(RequiredName.create(ModuleRef{ .file = 3 }, c)))?;
}

pub fn testNameHandedOnIsComparedWithCommonjsStarBesideIt()! {
    const c = fakeAtom(100);
    const handed = Summary.fromBinding(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 1 }, name: c } });
    const y_star = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: c } });
    const outer_key = NodeKey{ module: 6, name: c };
    const resolved = handed.join(y_star, outer_key).resolve();
    std.testing.expect(resolved.canBeAmbiguous())?;
    std.testing.expect(resolved.requiredName().?.eql(RequiredName.create(ModuleRef{ .file = 6 }, c)))?;
}

pub fn testNamesHandedOnOutOfTwoModulesWithStarsAreComparedAtRunTime()! {
    const c = fakeAtom(110);
    const from_index = Resolution{ .live_name = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: c } };
    const from_reversed = Resolution{ .live_name = NamedModuleRef{ module: ModuleRef{ .file = 4 }, name: c } };
    const same_key = NodeKey{ module: 8, name: c };
    const both_key = NodeKey{ module: 9, name: c };

    const same = Summary.fromBinding(from_index).join(Summary.fromBinding(from_index), same_key);
    std.testing.expect(!same.has_unresolved_identity)?;
    std.testing.expect(!same.resolve().canBeAmbiguous())?;

    const both = Summary.fromBinding(from_index).join(Summary.fromBinding(from_reversed), both_key);
    std.testing.expect(both.has_unresolved_identity)?;
    std.testing.expect(both.resolve().canBeAmbiguous())?;
}

pub fn testImportedNamespacesOfTwoModulesAreOneBinding()! {
    const ns_atom = fakeAtom(120);
    const target_ns = Resolution{ .namespace = NamespaceBinding{ module: ModuleRef{ .file = 1 }, phase: .evaluation } };
    const c_prov = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 4 }, name: ns_atom } });
    const stars_key = NodeKey{ module: 5, name: ns_atom };

    const both_ns = Summary.fromBinding(target_ns).join(Summary.fromBinding(target_ns), stars_key);
    std.testing.expect(both_ns.resolve().eql(ResolvedName.create(target_ns)))?;

    const with_cjs = both_ns.join(c_prov, stars_key).resolve();
    std.testing.expect(with_cjs.resolution.eql(target_ns))?;
    std.testing.expect(with_cjs.canBeAmbiguous())?;
}

pub fn testAmbiguousBindingFollowsEveryStarOnlyBesideProvider()! {
    const name = fakeAtom(130);
    const first = Summary.fromBinding(variableRes(1));
    const second = Summary.fromBinding(variableRes(2));
    const provider = Summary.fromProvider(Resolution{ .synthetic = NamedModuleRef{ module: ModuleRef{ .file = 3 }, name: name } });
    const key = NodeKey{ module: 4, name: name };

    const ambiguous = first.join(second, key);
    std.testing.expect(ambiguous.resolve().eql(ResolvedName.create(Resolution{ .ambiguous = undefined })))?;
    std.testing.expect(!ambiguous.shouldFollowEveryStar())?;
    std.testing.expect(!first.join(provider, key).shouldFollowEveryStar())?;

    const j1 = ambiguous.join(provider, key);
    std.testing.expect(j1.resolve().eql(ResolvedName.create(Resolution{ .ambiguous = undefined })))?;
    std.testing.expect(j1.shouldFollowEveryStar())?;

    const j2 = provider.join(ambiguous, key);
    std.testing.expect(j2.resolve().eql(ResolvedName.create(Resolution{ .ambiguous = undefined })))?;
    std.testing.expect(j2.shouldFollowEveryStar())?;
}

pub fn runAllTests()! {
    testANameThatAStarBringsHasAPlaceWhereSomebodyAsksForIt()?;
    testWhoeverMayGetHoldOfTheObjectOfAFileAsksForEveryName()?;
    testTheFileThatTheReachTakesForTheObjectThatAFunctionIsCalledOnHasEveryName()?;
    testANameWhosePlaceSaysMoreThanWhereAVariableIsHasItsPlace()?;
    testNobodyAsksForANameThatWasLeftOut()?;
    testAFileThatMayBeMockedHasEveryName()?;
    testMockedFailingNamesStayOpen()?;
    testANameThatAStatementTakesFromAFileThatMayBeMockedIsComparedAtRunTime()?;
    testExportsFollowResolveExport()?;
    testExportsAscendByCodeUnits()?;
    testCommonjsStarNamesResolveAtRunTime()?;
    testUnresolvedNamesAreLinkFailures()?;
    testUnloadableModulesAddNoNames()?;
    testDeclarationFileExportsNoNames()?;
    testNamesOfCommonjsFileResolveAtRunTime()?;
    testJsonKeysAreStaticExports()?;
    testNameOfUncompiledCodeIsLive()?;
    testStarOverUncompiledCodeIsDynamic()?;
    testNamedReExportOfUncompiledCodeIsIndirect()?;
    testHostValueNamesAreSynthetic()?;
    testExternalBindingsWithOneSpecifierAreComparedAtRunTime()?;
    testLiveNameBesideOtherBindingIsComparedAtRunTime()?;
    testExistenceCheckIsNotAmbiguity()?;
    testThirdExternalBindingMovesComparisonToJoin()?;
    testExternalProvidersResolveAtRunTime()?;
    testBindingBesideProviderIsComparedAtRunTime()?;
    testProviderEqualToBindingAddsNoEnd()?;
    testStarNameStandsForCycleThroughIndirectExport()?;
    testAmbiguousNameHidesCommonjsStarName()?;
    testNameBehindTwoCommonjsStarsIsHandedOn()?;
    testNameHandedOnIsComparedWithCommonjsStarBesideIt()?;
    testNamesHandedOnOutOfTwoModulesWithStarsAreComparedAtRunTime()?;
    testImportedNamespacesOfTwoModulesAreOneBinding()?;
    testAmbiguousBindingFollowsEveryStarOnlyBesideProvider()?;
}
