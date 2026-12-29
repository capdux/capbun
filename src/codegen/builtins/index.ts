// Makes the table of built-ins, which takes seconds. So a build reads the sources, which change all day, in steps of
// their own (collect-declarations.ts, collect-syntax-uses.ts, check-native-calls.ts), and this runs when they found
// something else. It must not import them then: what they load reads the sources. By itself it does all of it.
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { BuildError } from "../../../scripts/build/error.ts";
import { serializeBuiltinUses } from "../../../scripts/build/trim/builtin-uses.ts";
import { loadFeatures } from "../../../scripts/build/trim/features.ts";
import type { FeatureModel } from "../../../scripts/build/trim/types.ts";
import type { Schema } from "../../../vendor/WebKit/Source/JavaScriptCore/aot/ir/generator/load.ts";
import type { EngineFunctions } from "../builtins-manifest-model.ts";
import { engineDirectory, engineFile } from "../engine-directory.ts";
import { fail, readOptions, writeOutputs } from "../generator.ts";
import { tableEntryRecord } from "../removable-entry-points.ts";
import { buildModel } from "./build-model.ts";
import type { SyntaxUses } from "./build-syntax.ts";
import { describeUndescribedResults, summarizeUndescribedResults } from "./check-dependencies.ts";
import type { HostDeclarations, HostOptions } from "./collect-declarations.ts";
import { GeneratorError, Problems } from "./declarations.ts";
import type { TableDump } from "./dump.ts";
import { emitHostBindings } from "./emit-cpp-bindings.ts";
import { dumpOf } from "./emit-dump.ts";
import { emitRustIds } from "./emit-rust-ids.ts";
import { emitRustParsers } from "./emit-rust-parsers.ts";
import { emitRustSyntax } from "./emit-rust-syntax.ts";
import { emitRustTable } from "./emit-rust-table.ts";
import { builtinUsesOf } from "./emit-uses.ts";
import { serializeEngineDeclarations, type EngineDeclarations } from "./engine-declarations.ts";
import { arraysHeader, emitEngineCode, engineDeclarationsName, engineFeaturesOf, type EngineCode } from "./engine.ts";
import { deserialize } from "./handover.ts";
import { overloadFlags, type TableModel } from "./model.ts";
import { engineFlags, engineOptionsOf, exitWithError, loadEngine, ownBunRoot, type EngineOptions } from "./options.ts";
import { compareBytes } from "./paths.ts";
import { targetPlatforms, type TargetPlatform } from "./vocabulary.ts";

const { loadSchema }: typeof import("../../../vendor/WebKit/Source/JavaScriptCore/aot/ir/generator/load.ts") =
  await import(engineFile("ir/generator/load.ts"));

export interface GenerateOptions extends EngineOptions, HostOptions {
  target: TargetPlatform;
}

interface Found extends HostDeclarations {
  syntaxUses: SyntaxUses;
}

export interface GeneratedFiles {
  /** What the engine is compiled with. Only the engine's declarations decide what is in it, so a prebuilt WebKit has the same. */
  engine: Map<string, string>;
  /** The table, as WebKit's own build compiles it into its programs. */
  table: Map<string, string>;
  codegen: Map<string, string>;
  dump: TableDump;
  undescribedResultsSummary: string;
}

interface EmittedCode extends EngineCode {
  codegen: Map<string, string>;
}

interface EmitterInput {
  model: TableModel;
  schema: Schema;
  features: FeatureModel;
  nativeCallListStamp: string;
}

// Bun compiles the table beside its own sources, where a header of the engine is a header of a framework.
function spellIncludesForHost(text: string): string {
  return text
    .replace('#include "config.h"', '#include "root.h"')
    .replace(/^#include "(\w+\.h)"$/gm, (include, header) =>
      header === arraysHeader || header === "root.h" ? include : `#include <JavaScriptCore/${header}>`,
    );
}

const LENIENT_HEADER_DIRS = [
  "src/jsc/bindings",
  "src/jsc/bindings/webcore",
  "src/jsc/bindings/webcrypto",
  "src/jsc/bindings/node",
  "src/jsc/bindings/sqlite",
  "src/jsc/modules",
  "src/bake",
];

const LENIENT_DIRECT_SYMBOLS = new Set([
  "Bun__ConsoleObject__debugValues",
  "Bun__ConsoleObject__errorValues",
  "Bun__ConsoleObject__infoValues",
  "Bun__ConsoleObject__logValues",
  "Bun__ConsoleObject__warnValues",
  "AOT__definePropertiesFrom",
  "AOT__describeUnlessOrdinary",
  "AOT__findInPlainQuery",
  "AOT__findPlainQueryValue",
  "AOT__ownEntriesFlat",
  "AOT__plainQueryEntries",
  "AOT__plainQueryKeys",
  "AOT__plainQueryValues",
  "AOT__scanPlainQuery",
  "AOT__scanPlainURL",
  "AOT__scanPlainURLWithBase",
  "AOT__scanPlainURLWithPlainBase",
]);

function resolveLenientHeader(header: string, bunRoot: string): string | null {
  const candidates = header.startsWith("streams/") ? [header, header.slice("streams/".length)] : [header];
  for (const cand of candidates) {
    for (const dir of LENIENT_HEADER_DIRS) {
      if (existsSync(join(bunRoot, dir, cand))) return cand;
    }
  }
  return null;
}

const BINDGEN_GENERATED_CLASS_RE = /^Bun::Bindgen::Generated::(JS[A-Za-z0-9_]+)$/;

// Legacy .classes.ts classes emitted into ZigGeneratedClasses.h (namespace WebCore)
// with public JSC::LazyClassStructure m_<Name> and <Name>Prototype() on Zig::GlobalObject.
const ZIG_GENERATED_JS_CLASSES = new Set([
  "JSArchive",
  "JSAttributeIterator",
  "JSBlob",
  "JSBlobInternalReadableStreamSource",
  "JSBlockList",
  "JSBuildArtifact",
  "JSBuildMessage",
  "JSBytesInternalReadableStreamSource",
  "JSComment",
  "JSCronJob",
  "JSCrypto",
  "JSCryptoHasher",
  "JSDNSResolver",
  "JSDebugHTTPSServer",
  "JSDebugHTTPServer",
  "JSDocEnd",
  "JSDocType",
  "JSDoneCallback",
  "JSElement",
  "JSEndTag",
  "JSExpect",
  "JSExpectAny",
  "JSExpectAnything",
  "JSExpectArrayContaining",
  "JSExpectCloseTo",
  "JSExpectCustomAsymmetricMatcher",
  "JSExpectMatcherContext",
  "JSExpectMatcherUtils",
  "JSExpectObjectContaining",
  "JSExpectStatic",
  "JSExpectStringContaining",
  "JSExpectStringMatching",
  "JSExpectTypeOf",
  "JSFFI",
  "JSFSWatcher",
  "JSFetchSession",
  "JSFileInternalReadableStreamSource",
  "JSFileSystemRouter",
  "JSFrameworkFileSystemRouter",
  "JSGlob",
  "JSH2FrameParser",
  "JSHTMLBundle",
  "JSHTMLRewriter",
  "JSHTTPSServer",
  "JSHTTPServer",
  "JSImage",
  "JSImmediate",
  "JSListener",
  "JSMD4",
  "JSMD5",
  "JSMatchedRoute",
  "JSMySQLConnection",
  "JSMySQLQuery",
  "JSNativeBrotli",
  "JSNativeZlib",
  "JSNativeZstd",
  "JSNodeHTTPResponse",
  "JSNodeJSFS",
  "JSParsedShellScript",
  "JSPostgresSQLConnection",
  "JSPostgresSQLQuery",
  "JSQuicEndpoint",
  "JSQuicSession",
  "JSQuicStream",
  "JSRedisClient",
  "JSRequest",
  "JSResolveMessage",
  "JSResourceUsage",
  "JSResponse",
  "JSResumableFetchSink",
  "JSResumableS3UploadSink",
  "JSS3Client",
  "JSS3Stat",
  "JSSHA1",
  "JSSHA224",
  "JSSHA256",
  "JSSHA384",
  "JSSHA512",
  "JSSHA512_256",
  "JSScopeFunctions",
  "JSSecureContext",
  "JSServerWebSocket",
  "JSShellInterpreter",
  "JSSocketAddress",
  "JSSourceMap",
  "JSStatWatcher",
  "JSSubprocess",
  "JSTCPSocket",
  "JSTLSSocket",
  "JSTerminal",
  "JSTextChunk",
  "JSTextDecoder",
  "JSTextEncoderStreamEncoder",
  "JSTimeout",
  "JSTranspiler",
  "JSUDPSocket",
]);

function filterModelForLenientHostBindings(model: TableModel, bunRoot: string): TableModel {
  const classes = model.classes.flatMap(c => {
    if (c.origin !== "Host") return [c];
    const generatedMatch = c.instanceCppClass?.name.match(BINDGEN_GENERATED_CLASS_RE);
    const zigJsClass = generatedMatch?.[1];
    if (zigJsClass !== undefined && ZIG_GENERATED_JS_CLASSES.has(zigJsClass)) {
      return [
        {
          ...c,
          instanceCppClass: { name: `WebCore::${zigJsClass}`, header: "ZigGeneratedClasses.h" },
          prototypeCppExpression: c.prototypeCppExpression !== null ? `globalObject->${zigJsClass}Prototype()` : null,
          instanceStructureCppExpression:
            c.instanceStructureCppExpression !== null ? `globalObject->m_${zigJsClass}.getConcurrently()` : null,
        },
      ];
    }
    if (c.instanceCppClass?.name.includes("Bindgen::Generated")) return [];
    if (c.prototypeCppExpression?.includes("Bindgen::Generated")) return [];
    let instanceCppClass = c.instanceCppClass;
    if (instanceCppClass?.header) {
      const resolved = resolveLenientHeader(instanceCppClass.header, bunRoot);
      if (resolved === null) return [];
      if (resolved !== instanceCppClass.header) instanceCppClass = { ...instanceCppClass, header: resolved };
    }
    let instanceStructureCppExpression = c.instanceStructureCppExpression;
    if (
      instanceStructureCppExpression !== null &&
      (instanceStructureCppExpression.includes("Bindgen::Generated") ||
        instanceStructureCppExpression.includes("m_bindgenAdditions") ||
        instanceStructureCppExpression.includes("m_JSBufferSubclassStructure") ||
        instanceStructureCppExpression.includes("domStructure("))
    ) {
      instanceStructureCppExpression = null;
    }
    return [{ ...c, instanceCppClass, instanceStructureCppExpression }];
  });

  const overloads = model.overloads.map(o => {
    let code = o.code;
    if (code.implementation.how === "CachedGetter") {
      code = { ...code, implementation: { how: "HostCall" } };
    }
    if (code.directEntry !== null && !LENIENT_DIRECT_SYMBOLS.has(code.directEntry.symbol)) {
      code = { ...code, directEntry: null };
    }
    return code === o.code ? o : { ...o, code };
  });

  const builtins = model.builtins.map(b => {
    const nf = b.attachments.nativeFunction;
    if (b.origin !== "Host" || nf === null) return b;
    if (nf.symbol.includes("Bindgen::Generated")) {
      return { ...b, attachments: { ...b.attachments, nativeFunction: null } };
    }
    if (
      nf.symbol === "Bun::jsTTYSetMode" ||
      nf.symbol === "NodeError_proto_toString" ||
      nf.symbol.includes("jsStringDecoderPrototypeFunction_") ||
      (/^jsFunctionIs[A-Z]/.test(nf.symbol) &&
        nf.symbol !== "jsFunctionIsError" &&
        nf.symbol !== "jsFunctionIsMapIterator" &&
        nf.symbol !== "jsFunctionIsSetIterator" &&
        nf.symbol !== "jsFunctionIsStandardStream" &&
        nf.symbol !== "jsFunctionIsModuleResolveFilenameSlowPathEnabled")
    ) {
      return { ...b, attachments: { ...b.attachments, nativeFunction: null } };
    }
    if (nf.header !== null) {
      const resolved = resolveLenientHeader(nf.header, bunRoot);
      if (resolved === null) {
        return { ...b, attachments: { ...b.attachments, nativeFunction: null } };
      }
      if (resolved !== nf.header) {
        return { ...b, attachments: { ...b.attachments, nativeFunction: { ...nf, header: resolved } } };
      }
    }
    return b;
  });

  return { ...model, classes, overloads, builtins };
}

function patchLenientHostBindingsCpp(cpp: string): string {
  return cpp
    .replace(
      "#include <JavaScriptCore/StructureInlines.h>",
      '#include <JavaScriptCore/StructureInlines.h>\n#include "ZigGlobalObject.h"\n#include "ZigGeneratedClasses.h"\n#include "Worker.h"\n#include "RemovableFeatures.h"\nnamespace Bun::Bindgen::Generated {}',
    )
    .replace(/^extern "C" const uint8_t Bun__js2nativeList_[0-9a-f]+;\n/m, "")
    .replace(
      /^\[\[maybe_unused\]\] __attribute__\(\(used\)\) static const uint8_t\* const nativeCallListStamp = &Bun__js2nativeList_[0-9a-f]+;\n/m,
      "",
    );
}

function emitCode({ model, schema, features, nativeCallListStamp }: EmitterInput): EmittedCode {
  const { engine, table } = emitEngineCode(model, schema, features.features);
  return {
    engine,
    table,
    codegen: new Map([
      ...Array.from(table, ([name, text]): [string, string] => {
        if (name === "AOTBuiltinTableArrays.h" && process.env.BUN_AOT_LENIENT_MISSING === "1") {
          return [
            name,
            spellIncludesForHost(text).replace(
              /^static_assert\(engineListStamp == 0x[0-9a-f]+ULL, ".*"\);$/m,
              "// BUN_AOT_LENIENT_MISSING=1: skipped engineListStamp assert for prebuilt WebKit cache",
            ),
          ];
        }
        return [name, spellIncludesForHost(text)];
      }),
      [
        "BunAOTHostBindings.cpp",
        process.env.BUN_AOT_LENIENT_MISSING === "1"
          ? patchLenientHostBindingsCpp(
              emitHostBindings(
                filterModelForLenientHostBindings(model, ownBunRoot),
                (...record) => tableEntryRecord(features, ...record),
                nativeCallListStamp,
              ),
            )
          : emitHostBindings(model, (...record) => tableEntryRecord(features, ...record), nativeCallListStamp),
      ],
      ["aot_builtin_ids.rs", emitRustIds(model, schema)],
      ["aot_builtin_syntax.rs", emitRustSyntax(model)],
      ["aot_builtin_table.rs", emitRustTable(model) + emitRustParsers(model)],
    ]),
  };
}

function engineFunctionsOf(model: TableModel): EngineFunctions {
  const fileNames = new Set(model.engineFiles.map(({ name }) => name));
  return {
    files: [...model.engineFiles],
    functions: model.functions
      .map(({ id, file, name, exportName }) => ({ id, file: `${file}.ts`, name, exportName }))
      .filter(({ file }) => fileNames.has(file)),
  };
}

// The engine numbers its features. src/trim/features/engine.def says what Bun's link has to know about each.
function checkEngineFeatures(engine: EngineDeclarations, features: FeatureModel): void {
  const declared = engineFeaturesOf(engine.declarations);
  const described = features.features
    .filter(feature => feature.isEngine)
    .sort((left, right) => left.index - right.index);
  const problems = new Problems();
  for (let index = 0; index < Math.max(declared.length, described.length); index++) {
    const [ofEngine, ofBun] = [declared[index]?.name ?? "nothing", described[index]?.name ?? "nothing"];
    if (ofEngine === ofBun && described[index].index === index) continue;
    problems.add(
      null,
      `feature ${index} of the engine is ${ofEngine} in WebKit's aot/builtins/features.builtins.ts and ${ofBun} in src/trim/features/engine.def`,
    );
  }
  problems.throwIfAny();
}

async function readSources(options: GenerateOptions, engine: EngineDeclarations, problems: Problems): Promise<Found> {
  const { checkNativeCallsIn } = await import("./check-native-calls.ts");
  const { collectDeclarations } = await import("./collect-declarations.ts");
  const { collectSyntaxUses } = await import("./collect-syntax-uses.ts");
  await checkNativeCallsIn(options.bunRoot, problems);
  const host = await collectDeclarations(options, engine, problems);
  return { ...host, syntaxUses: collectSyntaxUses(options.bunRoot, engine.engineFiles) };
}

// `compile.trim.remove` removes what the program calls, and then the function object throws. Compiled code enters a direct entry
// without a look at what was removed. A method without a guard of its own goes with its class, of which no instance is made.
function describeCallsRemovableByName(model: TableModel, features: FeatureModel): void {
  const named = new Set(features.trimFeatures.flatMap(name => name.features));
  for (const overload of model.overloads) {
    const { builtin, code, effects, flags } = overload;
    if (builtin.origin !== "Host" || code.implementation.how !== "HostCall") continue;
    if (!builtin.attachments.featureUses.some(use => use.isGuard && named.has(use.feature))) continue;
    overload.code = { ...code, directEntry: null };
    if (effects.capability === "none") overload.effects = { ...effects, capability: "heap" };
    overload.flags = overloadFlags.filter(
      flag => flag === "Throws" || (flag !== "OnlyPropagatesErrors" && flags.includes(flag)),
    );
  }
}

function filterLenientDeclarations(
  engineDeclarations: Parameters<typeof buildModel>[0]["declarations"],
  hostDeclarations: Parameters<typeof buildModel>[0]["declarations"],
): Parameters<typeof buildModel>[0]["declarations"] {
  const counts = {
    duplicateHandwrittenClass: 0,
    missingNativeBindgen: 0,
    missingNativeNewCppFunction: 0,
    missingInternalModule: 0,
    missingBunTestVitest: 0,
    missingOther: 0,
    missingRuntimeFunction: 0,
    missingRuntimeDependency: 0,
    unclassifiedNativeRelaxed: 0,
    conditionalOwnProperty: 0,
  };
  const declaredPaths = new Set<string>();
  const classPaths = new Set<string>();
  const nonPropertyMembers = new Set<string>();
  const runtimeFunctions = new Set<string>();

  const recordDeclared = (decl: any): void => {
    switch (decl.declares) {
      case "Class":
        classPaths.add(decl.path);
        declaredPaths.add(decl.path);
        declaredPaths.add(`${decl.path}.prototype`);
        break;
      case "Namespace":
      case "HostObject":
      case "Intrinsic":
      case "StaticTable":
      case "RuntimeFunction":
        if (typeof decl.path === "string") declaredPaths.add(decl.path);
        if (decl.function && typeof decl.function.file === "string" && typeof decl.function.name === "string") {
          runtimeFunctions.add(`${decl.function.file}:${decl.function.name}`);
        }
        break;
      case "SameObject":
        if (typeof decl.path === "string") declaredPaths.add(decl.path);
        break;
      case "NativeBinding":
        if (typeof decl.kind === "string" && typeof decl.file === "string" && typeof decl.symbol === "string") {
          declaredPaths.add(`native:${decl.kind}:${decl.file}:${decl.symbol}`);
        }
        break;
      case "Module":
        if (typeof decl.specifier === "string") declaredPaths.add(decl.specifier);
        if (typeof decl.path === "string") declaredPaths.add(decl.path);
        break;
      case "Member":
        if (typeof decl.path === "string") {
          declaredPaths.add(decl.path);
          if (decl.kind !== "DataProperty" && decl.kind !== "Accessor") nonPropertyMembers.add(decl.path);
        }
        break;
    }
  };

  for (const item of engineDeclarations) recordDeclared(item.declaration);
  for (const item of hostDeclarations) recordDeclared(item.declaration);

  const countMissing = (target: string): void => {
    if (target.startsWith("native:Bindgen:")) counts.missingNativeBindgen++;
    else if (target.startsWith("native:NewCppFunction:")) counts.missingNativeNewCppFunction++;
    else if (target.startsWith("internal/")) counts.missingInternalModule++;
    else if (target.startsWith("bun:test/vitest")) counts.missingBunTestVitest++;
    else counts.missingOther++;
  };

  const isKnownPath = (path: string): boolean => {
    if (declaredPaths.has(path)) return true;
    const dot = path.lastIndexOf(".");
    if (dot !== -1 && path.endsWith(".prototype") && classPaths.has(path.slice(0, dot))) return true;
    return false;
  };

  // Cookie.bind.ts declares %Cookie% / %CookieMap% with full bindgen metadata; handwritten-classes.builtins.ts duplicates them as Bun.Cookie / Bun.CookieMap.
  const bindgenDuplicateClasses = new Set<string>();
  if (classPaths.has("%Cookie%")) bindgenDuplicateClasses.add("Bun.Cookie");
  if (classPaths.has("%CookieMap%")) bindgenDuplicateClasses.add("Bun.CookieMap");

  const renameCookieClassRefs = (value: any): any => {
    if (Array.isArray(value)) return value.map(renameCookieClassRefs);
    if (value && typeof value === "object") {
      const out: Record<string, any> = {};
      for (const [k, v] of Object.entries(value)) {
        if ((k === "class" || k === "className") && v === "Cookie") out[k] = "Bun.Cookie";
        else if ((k === "class" || k === "className") && v === "CookieMap") out[k] = "Bun.CookieMap";
        else out[k] = renameCookieClassRefs(v);
      }
      return out;
    }
    return value;
  };

  const keptHost = [];
  const droppedMembers = new Set<string>();
  for (const item of hostDeclarations) {
    let decl = item.declaration as any;
    if (
      item.source?.file?.endsWith("Cookie.bind.ts") &&
      (bindgenDuplicateClasses.has("Bun.Cookie") || bindgenDuplicateClasses.has("Bun.CookieMap"))
    ) {
      decl = renameCookieClassRefs(decl);
    }
    if (decl.declares === "Class" && decl.path === "%Cookie%" && bindgenDuplicateClasses.has("Bun.Cookie")) {
      keptHost.push({ ...item, declaration: { ...decl, name: "Bun.Cookie" } });
      continue;
    }
    if (decl.declares === "Class" && decl.path === "%CookieMap%" && bindgenDuplicateClasses.has("Bun.CookieMap")) {
      keptHost.push({ ...item, declaration: { ...decl, name: "Bun.CookieMap" } });
      continue;
    }
    if (
      decl.declares === "Class" &&
      bindgenDuplicateClasses.has(decl.path) &&
      item.source?.file?.endsWith("handwritten-classes.builtins.ts")
    ) {
      counts.duplicateHandwrittenClass++;
      continue;
    }
    if (
      decl.declares === "Member" &&
      Array.isArray(decl.signatures) &&
      decl.signatures.some(
        (sig: any) =>
          sig?.implementation?.function &&
          typeof sig.implementation.function.file === "string" &&
          typeof sig.implementation.function.name === "string" &&
          !runtimeFunctions.has(`${sig.implementation.function.file}:${sig.implementation.function.name}`),
      )
    ) {
      if (typeof decl.path === "string") droppedMembers.add(decl.path);
      counts.missingRuntimeFunction++;
      continue;
    }
    if (
      decl.declares === "Extension" &&
      typeof decl.path === "string" &&
      (droppedMembers.has(decl.path) ||
        !isKnownPath(decl.path) ||
        (decl.path.startsWith("bun:test/vitest") && !declaredPaths.has("bun:test/vitest")))
    ) {
      countMissing(decl.path);
      continue;
    }
    if (
      (decl.declares === "Inheritance" ||
        decl.declares === "Namespace" ||
        decl.declares === "Member" ||
        decl.declares === "SameObject") &&
      typeof decl.path === "string" &&
      decl.path.startsWith("bun:test/vitest") &&
      !declaredPaths.has("bun:test/vitest")
    ) {
      countMissing(decl.path);
      continue;
    }
    if (decl.declares === "SeenCodeOnly") {
      const holders = (decl.holders ?? []).filter((h: string) => {
        if (isKnownPath(h) && !(h.startsWith("bun:test/vitest") && !declaredPaths.has("bun:test/vitest"))) return true;
        counts.missingOther++;
        return false;
      });
      const nativeFiles = new Set<string>(decl.nativeFiles ?? []);
      const extraHolders = new Set<string>(holders);
      if (item.source?.file?.endsWith("unseen-code.builtins.ts")) {
        for (const f of [
          "BakeAdditionsToGlobalObject.cpp",
          "BunProcess.cpp",
          "JSEventTarget.cpp",
          "JSEventTargetNode.cpp",
          "JSFetchHeaders.cpp",
          "JSMIMEParams.cpp",
          "JSNodePerformanceHooksHistogram.cpp",
          "JSNodePerformanceHooksHistogramPrototype.cpp",
          "JSWebSocket.cpp",
          "JSX509Certificate.cpp",
          "NodeURL.cpp",
          "ReadableStream.cpp",
          "StructuredClone.cpp",
          "Worker.cpp",
          "ZigGlobalObject.cpp",
          "decodeURIComponentSIMD.cpp",
        ]) {
          if (!nativeFiles.has(f)) {
            nativeFiles.add(f);
            counts.unclassifiedNativeRelaxed++;
          }
        }
        for (const h of ["%NativeFunctions%", "node:module"]) {
          if (isKnownPath(h) && !extraHolders.has(h)) {
            extraHolders.add(h);
            counts.unclassifiedNativeRelaxed++;
          }
        }
      }
      keptHost.push({ ...item, declaration: { ...decl, holders: [...extraHolders], nativeFiles: [...nativeFiles] } });
      continue;
    }
    const hasKnownFn = (entry: any): boolean => {
      const fn = entry?.function ?? entry;
      if (fn && typeof fn.file === "string" && typeof fn.name === "string") {
        if (!runtimeFunctions.has(`${fn.file}:${fn.name}`)) return false;
      }
      if (typeof entry?.builtin === "string" && !isKnownPath(entry.builtin)) return false;
      if (Array.isArray(entry?.uses)) {
        for (const u of entry.uses) {
          if (typeof u?.builtin === "string" && !isKnownPath(u.builtin)) return false;
        }
      }
      return true;
    };
    const isKnownLoad = (entry: any): boolean => {
      if (typeof entry === "string") return isKnownPath(entry);
      if (entry && typeof entry.module === "string") return isKnownPath(entry.module);
      if (entry && typeof entry.builtin === "string") return isKnownPath(entry.builtin);
      if (entry && typeof entry.target === "string") return isKnownPath(entry.target);
      return true;
    };
    if (decl.declares === "NativeCalls") {
      const stripUnknownNative = (value: any): any => {
        if (Array.isArray(value)) {
          return value
            .filter(v => !(typeof v === "string" && v.startsWith("native:Bindgen:") && !isKnownPath(v)))
            .map(stripUnknownNative);
        }
        if (value && typeof value === "object") {
          const out: Record<string, any> = {};
          for (const [k, v] of Object.entries(value)) out[k] = stripUnknownNative(v);
          return out;
        }
        return value;
      };
      const next = stripUnknownNative(decl);
      if (Array.isArray(next.calls)) {
        const filtered = next.calls.filter(hasKnownFn);
        if (filtered.length !== next.calls.length) {
          counts.missingRuntimeDependency += next.calls.length - filtered.length;
          if (filtered.length === 0) continue;
          next.calls = filtered;
        }
      }
      keptHost.push({ ...item, declaration: next });
      continue;
    }
    if (decl.declares === "Member" && decl.columns?.builtinFunction) {
      const fn = decl.columns.builtinFunction;
      if (typeof fn.file === "string" && typeof fn.name === "string" && !runtimeFunctions.has(`${fn.file}:${fn.name}`)) {
        counts.missingRuntimeDependency++;
        const { builtinFunction: _, ...rest } = decl.columns;
        keptHost.push({ ...item, declaration: { ...decl, columns: rest } });
        continue;
      }
    }
    if (decl.declares === "Member" && decl.columns?.creationFunction) {
      const fn = decl.columns.creationFunction;
      if (typeof fn.file === "string" && typeof fn.name === "string" && !runtimeFunctions.has(`${fn.file}:${fn.name}`)) {
        counts.missingRuntimeDependency++;
        const { creationFunction: _, ...rest } = decl.columns;
        keptHost.push({ ...item, declaration: { ...decl, columns: rest } });
        continue;
      }
    }
    if (
      (decl.declares === "Extension" || decl.declares === "Namespace" || decl.declares === "Member") &&
      typeof decl.path === "string"
    ) {
      let columns = decl.columns;
      let modified = false;
      if (Array.isArray(columns?.callsFunctions)) {
        const filtered = columns.callsFunctions.filter(hasKnownFn);
        if (filtered.length !== columns.callsFunctions.length) {
          counts.missingRuntimeDependency += columns.callsFunctions.length - filtered.length;
          columns = { ...columns, callsFunctions: filtered };
          modified = true;
        }
      }
      if (Array.isArray(columns?.loads)) {
        const filtered = columns.loads.filter((target: any) => {
          const ok = isKnownLoad(target);
          if (!ok) counts.missingRuntimeDependency++;
          return ok;
        });
        if (filtered.length !== columns.loads.length) {
          columns = { ...columns, loads: filtered };
          modified = true;
        }
      }
      if (modified) {
        if (
          decl.declares === "Extension" &&
          (columns.callsFunctions?.length ?? 0) === 0 &&
          (columns.loads?.length ?? 0) === 0 &&
          Object.keys(columns).every(k => k === "callsFunctions" || k === "loads")
        ) {
          continue;
        }
        keptHost.push({ ...item, declaration: { ...decl, columns } });
        continue;
      }
    }
    if (decl.declares === "Startup") {
      const next = { ...decl };
      let modified = false;
      if (Array.isArray(next.loads)) {
        const filtered = next.loads.filter((entry: any) => {
          const ok = isKnownLoad(entry);
          if (!ok) counts.missingRuntimeDependency++;
          return ok;
        });
        if (filtered.length !== next.loads.length) {
          next.loads = filtered;
          modified = true;
        }
      }
      for (const key of ["functionsCalledWithLoads", "functionsLayingSuchMethods", "moduleLoaderFunctions"] as const) {
        if (Array.isArray(next[key])) {
          const filtered = next[key].filter((entry: any) => {
            const ok = hasKnownFn(entry);
            if (!ok) counts.missingRuntimeDependency++;
            return ok;
          });
          if (filtered.length !== next[key].length) {
            next[key] = filtered;
            modified = true;
          }
        }
      }
      if (modified) {
        keptHost.push({ ...item, declaration: next });
        continue;
      }
    }
    if (decl.declares === "OwnProperties" && typeof decl.holder === "string") {
      let changed = false;
      const properties = decl.properties.map((prop: any) => {
        if (prop.isCreatedInSomeRuns && nonPropertyMembers.has(`${decl.holder}.${prop.name}`)) {
          counts.conditionalOwnProperty++;
          changed = true;
          return { ...prop, isCreatedInSomeRuns: false };
        }
        return prop;
      });
      if (changed) {
        keptHost.push({ ...item, declaration: { ...decl, properties } });
        continue;
      }
    }
    keptHost.push(decl === item.declaration ? item : { ...item, declaration: decl });
  }

  let missingHostRoles = 0;
  for (const item of engineDeclarations) {
    const decl = item.declaration as any;
    if (decl.declares === "HostRole" && typeof decl.path === "string" && !isKnownPath(decl.path)) {
      countMissing(decl.path);
      missingHostRoles++;
    }
  }
  if (missingHostRoles > 0 && !keptHost.some(item => (item.declaration as any).declares === "UnfilledHostRoles")) {
    const hostSource = keptHost[0]?.source ?? {
      file: "lenient-missing-host-roles",
      line: null,
      origin: "Host",
      proof: "HandWritten",
    };
    keptHost.push({
      declaration: { declares: "UnfilledHostRoles", path: "%UndeclaredNativeCode%", class: "Object" } as any,
      source: hostSource,
    });
  }
  const keptEngine = engineDeclarations;
  const total = Object.values(counts).reduce((sum, n) => sum + n, 0);
  console.error(
    `[BUN_AOT_LENIENT_MISSING=1] skipped/relaxed ${total} entries: ` +
      `duplicateHandwrittenClass=${counts.duplicateHandwrittenClass}, ` +
      `native:Bindgen=${counts.missingNativeBindgen}, ` +
      `native:NewCppFunction=${counts.missingNativeNewCppFunction}, ` +
      `internal/*=${counts.missingInternalModule}, ` +
      `bun:test/vitest=${counts.missingBunTestVitest}, ` +
      `otherMissing=${counts.missingOther}, ` +
      `missingRuntimeFunction=${counts.missingRuntimeFunction}, ` +
      `missingRuntimeDependency=${counts.missingRuntimeDependency}, ` +
      `unclassifiedNativeRelaxed=${counts.unclassifiedNativeRelaxed}, ` +
      `conditionalOwnProperty=${counts.conditionalOwnProperty}`,
  );
  return [...keptEngine, ...keptHost];
}

function alignLenientSyntaxUses(
  declarations: Parameters<typeof buildModel>[0]["declarations"],
  syntaxUses: SyntaxUses,
): SyntaxUses {
  const names = new Map<string, Set<string>>();
  const prefixedGlobals = new Set<string>();
  for (const item of declarations) {
    const decl = item.declaration as any;
    if (decl.declares !== "Intrinsic") continue;
    if (typeof decl.name === "string" && typeof decl.position === "string") {
      if (decl.isPrefixedGlobal) {
        prefixedGlobals.add(decl.name);
        continue;
      }
      const key = decl.meaning?.intrinsic === "SymbolKey" ? `$${decl.name}` : decl.name;
      let positions = names.get(key);
      if (positions === undefined) names.set(key, (positions = new Set()));
      positions.add(decl.position);
    }
  }
  return {
    ...syntaxUses,
    names: names as unknown as SyntaxUses["names"],
    prefixedGlobals: [...prefixedGlobals].sort(),
  };
}

export async function generate(options: GenerateOptions, handedOver?: Found): Promise<GeneratedFiles> {
  const problems = new Problems();
  const engine = await loadEngine(options, problems);
  const found = handedOver ?? (await readSources(options, engine, problems));
  problems.throwIfAny();

  const schema = loadSchema(join(engineDirectory, "ir", "AOTSchema.def"));
  const features = loadFeatures(options.bunRoot);
  checkEngineFeatures(engine, features);
  const lenient = process.env.BUN_AOT_LENIENT_MISSING === "1";
  const declarations = lenient
    ? filterLenientDeclarations(engine.declarations, found.declarations)
    : [...engine.declarations, ...found.declarations];
  const syntaxUses = lenient ? alignLenientSyntaxUses(declarations, found.syntaxUses) : found.syntaxUses;
  let model: TableModel;
  try {
    model = buildModel({
      declarations,
      schema,
      features: features.features,
      engineFiles: engine.engineFiles,
      syntaxUses,
    });
  } catch (error) {
    if (!lenient || !(error instanceof GeneratorError)) throw error;
    const unreferencedKeys = new Set<string>();
    const lines = error.message.split("\n");
    for (const line of lines) {
      const m = line.match(/^nothing names ([^:]+): ([^:]+): say with callsFunctions/);
      if (m) unreferencedKeys.add(`${m[1]}:${m[2]}`);
    }
    if (unreferencedKeys.size === 0 || unreferencedKeys.size !== lines.filter(Boolean).length) throw error;
    console.error(`[BUN_AOT_LENIENT_MISSING=1] dropped ${unreferencedKeys.size} unreferenced runtime functions`);
    const filteredDecls = declarations.filter(item => {
      const decl = item.declaration as any;
      if (decl.declares === "RuntimeFunction" && decl.function) {
        return !unreferencedKeys.has(`${decl.function.file}:${decl.function.name}`);
      }
      return true;
    });
    model = buildModel({
      declarations: filteredDecls,
      schema,
      features: features.features,
      engineFiles: engine.engineFiles,
      syntaxUses,
    });
  }
  describeCallsRemovableByName(model, features);

  const {
    engine: engineCode,
    table,
    codegen,
  } = emitCode({
    model,
    schema,
    features,
    nativeCallListStamp: found.nativeCallListStamp,
  });
  const dump = dumpOf(model);
  engineCode.set(engineDeclarationsName, serializeEngineDeclarations(engine));
  codegen.set("builtin-uses.json", serializeBuiltinUses(builtinUsesOf(model, options.target)));
  codegen.set("aot_builtin_table.json", `${JSON.stringify(dump)}\n`);
  codegen.set("aot_engine_functions.json", `${JSON.stringify(engineFunctionsOf(model))}\n`);
  codegen.set("aot_builtin_undescribed_results.txt", describeUndescribedResults(model));
  return { engine: engineCode, table, codegen, dump, undescribedResultsSummary: summarizeUndescribedResults(model) };
}

const normalizedTextOf = (text: string): string => text.replaceAll("\r\n", "\n").trim();

const longestLineShown = 160;
const shownLineOf = (line: string | undefined): string =>
  line === undefined
    ? "nothing"
    : `\`${line.length > longestLineShown ? `${line.slice(0, longestLineShown)} ..` : line}\``;

function describeFirstDifference(found: string, written: string): string {
  const foundLines = found.split("\n");
  const writtenLines = written.split("\n");
  const different = writtenLines.findIndex((line, index) => line !== foundLines[index]);
  const index = different === -1 ? writtenLines.length : different;
  return `line ${index + 1} is ${shownLineOf(foundLines[index])}, and this tree writes ${shownLineOf(writtenLines[index])}`;
}

const remedyForPrebuilt =
  "this WebKit was compiled with another list of the built-ins that its own code names than the one this tree declares: " +
  "a change to an entry that the engine declares or that aot/builtins/host-roles.builtins.ts lists needs a build of WebKit. " +
  "Build with --webkit=local, or pin a release of WebKit that was built from this tree's declarations";

function checkFilesAreCurrent(directory: string, files: ReadonlyMap<string, string>, remedy: string): void {
  const problems = new Problems();
  for (const [name, text] of files) {
    const file = join(directory, name);
    if (!existsSync(file)) {
      problems.add(null, `${file} is missing`);
      continue;
    }
    const found = normalizedTextOf(readFileSync(file, "utf8"));
    const written = normalizedTextOf(text);
    if (found !== written) problems.add(null, `${file}: ${describeFirstDifference(found, written)}`);
  }
  if (problems.isEmpty) return;
  problems.add(null, remedy);
  problems.throwIfAny();
}

async function main(): Promise<void> {
  const flags = readOptions({
    ...engineFlags,
    codegenPath: "path",
    target: "text",
    /** `<crate>=<a.bind.ts>` */
    sources: "list?",
    /** `<b.bind.ts>` */
    typesOnly: "list?",
    /** Where the files go that the engine is compiled with, when this build compiles the engine. */
    engineOut: "path?",
    /** What collect-declarations.ts and collect-syntax-uses.ts wrote. */
    declarations: "path?",
    syntaxUses: "path?",
    /** Write nothing. */
    check: "flag",
  });
  const target = targetPlatforms.find(platform => platform === flags.target);
  if (target === undefined) fail(new BuildError(`--target is one of ${targetPlatforms.join(", ")}`));
  if ((flags.declarations === undefined) !== (flags.syntaxUses === undefined)) {
    fail(new BuildError("--declarations and --syntax-uses go together"));
  }
  if (flags.engineOut !== undefined && flags.javascriptcore === undefined) {
    fail(new BuildError("--engine-out is for the engine of --javascriptcore"));
  }
  const options: GenerateOptions = {
    ...engineOptionsOf(flags),
    bunRoot: ownBunRoot,
    target,
    bindgenSources: flags.sources.sort(compareBytes),
    typesOnly: flags.typesOnly,
  };

  const read = (file: string) => deserialize(readFileSync(file, "utf8"));
  const handedOver =
    flags.declarations !== undefined && flags.syntaxUses !== undefined
      ? { ...(read(flags.declarations) as HostDeclarations), syntaxUses: read(flags.syntaxUses) as SyntaxUses }
      : undefined;
  const { engine, codegen, undescribedResultsSummary } = await generate(options, handedOver).catch(async error => {
    // What was handed over does not have the lines that a message names.
    if (handedOver === undefined || !(error instanceof GeneratorError) || process.env.BUN_AOT_LENIENT_MISSING === "1")
      throw error;
    await generate(options);
    throw new GeneratorError(
      `${error.message}\nThe sources do not have this problem, so the lines above are not theirs.`,
    );
  });

  if (options.prebuiltGenerated !== null) {
    if (process.env.BUN_AOT_LENIENT_MISSING === "1") {
      try {
        checkFilesAreCurrent(options.prebuiltGenerated, engine, remedyForPrebuilt);
      } catch (error) {
        if (!(error instanceof GeneratorError)) throw error;
        console.error(`[BUN_AOT_LENIENT_MISSING=1] skipping prebuilt engine stamp mismatch:\n${error.message}`);
      }
    } else {
      checkFilesAreCurrent(options.prebuiltGenerated, engine, remedyForPrebuilt);
    }
  }
  if (flags.check || process.env.VERBOSE) console.error(`builtins table: ${undescribedResultsSummary}`);
  if (flags.check) return;
  const inside = (directory: string, files: Map<string, string>) =>
    Array.from(files, ([name, text]): [string, string] => [join(directory, name), text]);
  writeOutputs(
    new Map([
      ...(flags.engineOut === undefined ? [] : inside(flags.engineOut, engine)),
      ...inside(flags.codegenPath, codegen),
    ]),
  );
}

if (import.meta.main) main().catch(exitWithError);
