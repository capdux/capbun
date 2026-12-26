/**
 * Source list globbing.
 *
 * `globAllSources()` is called on every configure — new/deleted files are
 * picked up automatically. All patterns expand in a single pass so there's
 * one consistent filesystem snapshot; callers receive a plain struct, no
 * filesystem reads thereafter.
 *
 * Also runnable as a CLI to print a single list (for run-clang-format.sh,
 * ad-hoc inspection):
 *
 *   bun scripts/glob-sources.ts cxx    # one .cpp path per line
 *   bun scripts/glob-sources.ts        # list available fields
 */

import { globSync } from "node:fs";
import { dirname, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { assert } from "./build/error.ts";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");

interface SourcePattern {
  paths: string[];
  exclude?: string[];
  /** Allow matching zero files (for source lists not yet populated in this branch). */
  optional?: boolean;
}

/**
 * Source patterns. Field name → glob patterns (relative to repo root).
 *
 * To add a new source list: add an entry here. The `Sources` type and
 * `globAllSources()` pick it up automatically.
 */
const patterns = {
  /** `packages/bun-error/*` — error overlay page */
  bunError: {
    paths: ["packages/bun-error/*.{json,ts,tsx,css}", "packages/bun-error/img/*"],
  },
  /** `src/node-fallbacks/*.js` */
  nodeFallbacks: {
    paths: ["src/node-fallbacks/*.js"],
  },
  /** `*.classes.ts` — input to generate-classes codegen */
  zigGeneratedClasses: {
    paths: ["src/**/*.classes.ts"],
  },
  /** built-in modules bundled at build time */
  js: {
    paths: ["src/js/**/*.{js,ts}", "src/install/PackageManager/scanner-entry.ts"],
  },
  /** Bun's own declarations for the table of built-ins */
  builtinsTableDeclarations: {
    paths: ["src/codegen/builtins/host/*.builtins.ts"],
  },
  /** built-ins the AoT compiler implements in TypeScript, read by that generator */
  aotPrelude: {
    paths: ["src/aot/prelude/*.ts"],
  },
  /** native code that can load a runtime module, scanned by the generator of the table of built-ins */
  nativeModuleLoadSites: {
    paths: ["src/jsc/bindings/**/*.{cpp,h}", "src/jsc/modules/**/*.{cpp,h}", "src/runtime/**/*.{cpp,h}"],
    optional: true,
  },
  /** Rust that can call a function of the runtime's JavaScript, scanned by that generator beside the C++ above */
  nativeCallSites: {
    paths: ["src/jsc/**/*.rs", "src/runtime/**/*.rs", "src/uws/**/*.rs", "src/*_jsc/**/*.rs"],
    optional: true,
  },
  /** declarations of what `--trim` can remove */
  removableFeatures: {
    paths: ["src/trim/features/*.def"],
    optional: true,
  },
  /** the codegen scripts themselves */
  jsCodegen: {
    paths: ["src/codegen/*.ts"],
  },
  /** server-rendering runtime bundled into binary */
  bakeRuntime: {
    paths: ["src/bake/*.ts", "src/bake/*/*.{ts,css}"],
    exclude: ["src/bake/generated.ts"],
  },
  /** legacy bindgen input */
  bindgen: {
    paths: ["src/**/*.bind.ts"],
  },
  /** v2 bindgen input */
  bindgenV2: {
    paths: ["src/**/*.bindv2.ts"],
  },
  /** bindgen v2 generator code */
  bindgenV2Internal: {
    paths: ["src/codegen/bindgenv2/**/*.ts"],
  },
  /** NOT filtered; includes codegen-written files (see bun.ts) */
  zig: {
    paths: ["src/**/*.zig"],
  },
  /** all `*.cpp` compiled into bun (bindings, webcore, v8 shim, usockets) */
  cxx: {
    paths: [
      "src/io/*.cpp",
      "src/jsc/modules/*.cpp",
      "src/jsc/bindings/*.cpp",
      "src/jsc/bindings/webcore/*.cpp",
      "src/jsc/bindings/sqlite/*.cpp",
      "src/jsc/bindings/webcrypto/*.cpp",
      "src/jsc/bindings/webcrypto/*/*.cpp",
      "src/jsc/bindings/node/*.cpp",
      "src/jsc/bindings/node/crypto/*.cpp",
      "src/jsc/bindings/node/http/*.cpp",
      "src/jsc/bindings/v8/*.cpp",
      "src/jsc/bindings/v8/shim/*.cpp",
      "src/runtime/webview/*.cpp",
      "src/bake/*.cpp",
      "src/uws_sys/*.cpp",
      "src/simdutf_sys/*.cpp",
      "src/jsc/bindings/vm/*.cpp",
      "packages/bun-usockets/src/crypto/*.cpp",
    ],
  },
  /** the native tests of the AoT compiler that ask bun's table of built-ins: compiled like `cxx`, linked into testaot alone */
  aotNativeTests: {
    paths: ["test/aot/native/*.cpp"],
  },
  /** all `*.c` compiled into bun (usockets, llhttp, uv polyfills) */
  c: {
    paths: [
      "packages/bun-usockets/src/*.c",
      "packages/bun-usockets/src/eventing/*.c",
      "packages/bun-usockets/src/internal/*.c",
      "packages/bun-usockets/src/crypto/*.c",
      "src/jsc/bindings/uv-posix-polyfills.c",
      "src/jsc/bindings/uv-posix-stubs.c",
      "src/*.c",
      "src/jsc/bindings/node/http/llhttp/*.c",
    ],
  },
} satisfies Record<string, SourcePattern>;

/**
 * All globbed source lists. Each field is absolute paths, sorted.
 * Derived from `patterns` — add a pattern there and it appears here.
 */
export type Sources = { [K in keyof typeof patterns]: string[] };

/** Glob one source list. */
export function globSources(field: keyof Sources): string[] {
  const spec = patterns[field];
  const excludes = new Set((spec.exclude ?? []).map(normalize));
  const files: string[] = [];
  for (const pattern of spec.paths) {
    for (const rel of globSync(pattern, { cwd: root })) {
      const normalized = normalize(rel);
      if (excludes.has(normalized)) continue;
      files.push(resolve(root, normalized));
    }
  }
  files.sort((a, b) => a.localeCompare(b));
  if (!spec.optional) {
    assert(files.length > 0, `Source list '${field}' matched nothing`, {
      file: import.meta.url,
      hint: `Patterns: ${spec.paths.join(", ")}`,
    });
  }
  return files;
}

/**
 * Glob all source lists. Called once per configure.
 */
export function globAllSources(): Sources {
  const result = {} as Sources;

  for (const field of Object.keys(patterns) as (keyof Sources)[]) {
    result[field] = globSources(field);
  }

  return result;
}

/** Forward slashes, no leading ./ — for exclude-set comparisons. */
function normalize(p: string): string {
  return p.replace(/\\/g, "/").replace(/^\.\//, "");
}

// ───────────────────────────────────────────────────────────────────────────
// CLI — print one source list to stdout.
// ───────────────────────────────────────────────────────────────────────────

if (process.argv[1] === import.meta.filename) {
  const arg = process.argv[2];
  const sources = globAllSources();
  const print = (list: string[]) => {
    for (const abs of list) console.log(relative(root, abs).replaceAll("\\", "/"));
  };

  if (arg === "--all") {
    for (const list of Object.values(sources)) print(list);
  } else if (arg && arg in sources) {
    print(sources[arg as keyof Sources]);
  } else {
    const msg = arg ? `unknown field '${arg}'` : "usage: bun scripts/glob-sources.ts <field>|--all";
    console.error(`${msg}\nfields: ${Object.keys(sources).join(", ")}`);
    process.exit(1);
  }
}
