import { resolve } from "node:path";
import type { Sources } from "../glob-sources.ts";
import type { CodegenOutputs } from "./codegen.ts";
import type { Config } from "./config.ts";
import { assert } from "./error.ts";
import type { Ninja } from "./ninja.ts";
import { quoteArgs } from "./shell.ts";

export interface EngineSources {
  /** `Source/JavaScriptCore` of the checkout this graph compiles. Undefined when it links a prebuilt WebKit. */
  javaScriptCore: string | undefined;
  /** `Source/JavaScriptCore/aot`, of the checkout or of the prebuilt WebKit. The generators are files of it. */
  directory: string;
  schema: string;
  /** `aot/ir/generator/index.ts`. The engine has it, so that its own cmake build and this one run the same. */
  schemaGenerator: string;
  /** The schema's files and the generator's. */
  schemaInputs: string[];
  /** Where the C++ half goes. Undefined when the graph links a prebuilt WebKit, which was compiled with its own. */
  schemaGeneratedDirectory: string | undefined;
  schemaOutputs: string[];
  builtinsGeneratedDirectory: string;
  builtinTableInputs: string[];
  builtinTableOutputs: string[];
  /** The globals that the checkout is compiled without. The table has no entry at one or under it. */
  builtinsLeftOut: string[];
}

export type BuiltinTableTarget = "Darwin" | "Linux" | "Windows" | "FreeBSD" | "Android";

export function builtinTableTarget(cfg: Pick<Config, "os" | "abi">): BuiltinTableTarget {
  if (cfg.abi === "android") return "Android";
  switch (cfg.os) {
    case "darwin":
      return "Darwin";
    case "windows":
      return "Windows";
    case "freebsd":
      return "FreeBSD";
    case "linux":
      return "Linux";
  }
}

export function removableFeaturesJson(cfg: Pick<Config, "codegenDir">): string {
  return resolve(cfg.codegenDir, "removable-features.json");
}

export function builtinUsesJson(cfg: Pick<Config, "codegenDir">): string {
  return resolve(cfg.codegenDir, "builtin-uses.json");
}

export function engineFunctionsJson(cfg: Pick<Config, "codegenDir">): string {
  return resolve(cfg.codegenDir, "aot_engine_functions.json");
}

export function schemaHashHeader(cfg: Pick<Config, "codegenDir">): string {
  return resolve(cfg.codegenDir, "AOTSchemaHash.h");
}

export interface AotCtx {
  n: Ninja;
  cfg: Config;
  sources: Sources;
  o: CodegenOutputs;
  engine?: EngineSources;
  builtinTableSources: string[];
}

interface GenerateStep {
  script: string;
  desc: string;
  outputs: string[];
  inputs?: string[];
  validations?: string[];
  options: Record<string, string | string[] | boolean | undefined>;
}

function shJoin(cfg: Config, args: string[]): string {
  return quoteArgs(args, cfg.host.os === "windows");
}

function generate(ctx: AotCtx, step: GenerateStep): void {
  const { n, cfg, o } = ctx;
  const script = resolve(cfg.cwd, step.script);
  const flags = Object.entries(step.options).flatMap(([key, value]) => {
    const flag = `--${key.replace(/[A-Z]/g, letter => `-${letter.toLowerCase()}`)}`;
    if (value === undefined || value === false || (value !== true && value.length === 0)) return [];
    return value === true ? flag : `${flag}=${[value].flat().join(",")}`;
  });
  n.build({
    outputs: step.outputs,
    rule: "codegen",
    inputs: [script, ...(step.inputs ?? [])],
    validations: step.validations ?? [],
    vars: {
      cwd: cfg.cwd,
      desc: step.desc,
      args: shJoin(cfg, [script, ...flags]),
    },
  });
  o.all.push(...step.outputs);
}

/**
 * Emit `BunRemovableFeatures.h` + `removable-features.json` from `src/trim/features/*.def`.
 * Trimmed for pure CP/Zig Bun: no Rust `removable_features.rs` output.
 */
export function emitRemovableFeatures(ctx: AotCtx): void {
  const { cfg, sources, o } = ctx;
  const header = resolve(cfg.codegenDir, "BunRemovableFeatures.h");

  generate(ctx, {
    script: "src/codegen/generate-removable-features.ts",
    desc: "removable features",
    outputs: [header, removableFeaturesJson(cfg)],
    inputs: sources.removableFeatures,
    options: { root: cfg.cwd, codegenPath: cfg.codegenDir },
  });

  o.cppHeaders.push(header);
}

/**
 * Emit `AOTSchemaHash.h` (and engine-side schema outputs when building local WebKit).
 * Trimmed for pure CP/Zig Bun: no Rust `aot_schema*.rs` outputs.
 */
export function emitAotSchema(ctx: AotCtx): void {
  const { n, cfg, o, engine } = ctx;
  assert(engine !== undefined, "emitAotSchema needs an engine");
  const header = schemaHashHeader(cfg);
  const outputs = [...engine.schemaOutputs, header];
  n.build({
    outputs,
    rule: "codegen",
    inputs: engine.schemaInputs,
    vars: {
      cwd: cfg.cwd,
      desc: "AOTSchema.def",
      args: shJoin(cfg, [
        "run",
        engine.schemaGenerator,
        "--schema",
        engine.schema,
        ...(engine.schemaGeneratedDirectory === undefined ? [] : ["--engine-out", engine.schemaGeneratedDirectory]),
      ]),
    },
  });
  o.all.push(...outputs);
  o.cppHeaders.push(header);
}

/**
 * Emit the real AOT built-in table (`AOTBuiltinTable{Attachments,Builtins,Names,Overloads,Types}.cpp`,
 * `AOTBuiltinTableArrays.h`, and `BunAOTHostBindings.cpp`).
 * Trimmed for pure CP/Zig Bun: no Rust `rustInputs` outputs and no `emitBuiltinSources`.
 */
export function emitBuiltinsTable(ctx: AotCtx): void {
  const { cfg, sources, o, engine } = ctx;
  assert(engine !== undefined, "emitBuiltinsTable needs an engine");
  const engineInputs = [...engine.schemaInputs, ...engine.builtinTableInputs];
  const engineOptions = {
    engineDirectory: engine.directory,
    javascriptcore: engine.javaScriptCore,
    prebuiltGenerated: engine.javaScriptCore === undefined ? engine.builtinsGeneratedDirectory : undefined,
    leftOut: engine.builtinsLeftOut,
  };

  const declarations = resolve(cfg.codegenDir, "aot_host_declarations.json");
  generate(ctx, {
    script: "src/codegen/builtins/collect-declarations.ts",
    desc: "declarations of built-ins",
    outputs: [declarations],
    inputs: [...engineInputs, ...sources.builtinsTableDeclarations, ...sources.js, ...sources.aotPrelude],
    options: { ...engineOptions, output: declarations },
  });

  const syntaxUses = resolve(cfg.codegenDir, "aot_syntax_uses.json");
  generate(ctx, {
    script: "src/codegen/builtins/collect-syntax-uses.ts",
    desc: "uses of intrinsics",
    outputs: [syntaxUses],
    inputs: [...engineInputs, ...sources.js, ...sources.aotPrelude, o.rootInstall],
    options: { ...engineOptions, output: syntaxUses },
  });

  const cpp = resolve(cfg.codegenDir, "BunAOTHostBindings.cpp");
  const tableHeader = resolve(cfg.codegenDir, "AOTBuiltinTableArrays.h");
  const table = ["Attachments", "Builtins", "Names", "Overloads", "Types"].map(part =>
    resolve(cfg.codegenDir, `AOTBuiltinTable${part}.cpp`),
  );
  const data = [
    builtinUsesJson(cfg),
    resolve(cfg.codegenDir, "aot_builtin_table.json"),
    resolve(cfg.codegenDir, "aot_builtin_undescribed_results.txt"),
    engineFunctionsJson(cfg),
  ];

  generate(ctx, {
    script: "src/codegen/builtins/index.ts",
    desc: "the table of built-ins",
    outputs: [cpp, tableHeader, ...table, ...data, ...engine.builtinTableOutputs],
    inputs: [declarations, syntaxUses, ...engineInputs, ...sources.removableFeatures, o.rootInstall],
    options: {
      ...engineOptions,
      codegenPath: cfg.codegenDir,
      target: builtinTableTarget(cfg),
      engineOut: engine.javaScriptCore === undefined ? undefined : engine.builtinsGeneratedDirectory,
      declarations,
      syntaxUses,
    },
  });

  o.cppSources.push(cpp, ...table);
  ctx.builtinTableSources.push(...table);
  o.cppHeaders.push(tableHeader);
}

/** Emit the trimmed AOT codegen pipeline (no Rust outputs, no `builtin_sources.bin`). */
export function emitAotCodegen(ctx: AotCtx): void {
  emitRemovableFeatures(ctx);
  if (ctx.engine === undefined) return;
  emitAotSchema(ctx);
  emitBuiltinsTable(ctx);
}
