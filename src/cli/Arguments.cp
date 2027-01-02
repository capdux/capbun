@c {
    fn Bun__StartupOpts__disallowCodeGenFromStrings(lvl: u8);
    fn Bun__codeGenerationFromStrings(): u8;
}

@tls let tsconfig_override_buf: [4096]u8 = undefined;

pub struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: []const T,

    ~init() {
        _.allocator.free(_.slice);
    }
}

pub struct CloseGuard<T> {
    val: T,

    ~init() {
        _.val.close();
    }
}

struct AstStoreResetGuard {
    _dummy: u8 = 0,

    ~init() {
        js_ast.Stmt.Data.Store.reset();
        js_ast.Expr.Data.Store.reset();
    }
}

fn hasDotDotBackslash(s: []const u8): bool {
    let i: usize = 0;
    while (i + 2 < s.len) {
        if (s[i] == '.' && s[i + 1] == '.' && s[i + 2] == '\\') {
            if (i == 0 || s[i - 1] == '/' || s[i - 1] == '\\') {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

pub fn loader_resolver(input: string): !Api.Loader {
    if (option_loader := options.Loader.fromString(input)) {
        return option_loader.toAPI();
    }
    return error.InvalidLoader;
}

pub fn noop_resolver(input: string): !string {
    return input;
}

pub fn fileReadError(e: anyerror, stderr: auto, filename: string, kind: string): noreturn {
    stderr.writer().print("Error reading file \"{s}\" for {s}: {s}", .{ filename, kind, @errorName(e) }) catch {};
    std.process.exit(1);
}

pub fn readFile(
    allocator: std.mem.Allocator,
    cwd: string,
    filename: string,
): ![]u8 {
    let paths: [2]string = [ cwd, filename ];
    const outpath_guard = FreeGuard<u8>{
        allocator: allocator,
        slice: std.fs.path.resolve(allocator, &paths)?,
    };
    const posix_path = std.posix.toPosixPath(outpath_guard.slice)?;
    let file_guard = CloseGuard<std.fs.File>{
        val: bun.openFileZ(&posix_path, std.fs.File.OpenFlags{ mode: .read_only })?,
    };
    const size = file_guard.val.getEndPos()?;
    return file_guard.val.readToEndAlloc(allocator, size)?;
}

pub fn resolve_jsx_runtime(str: string): !Api.JsxRuntime {
    if (strings.eqlComptime(str, "automatic")) {
        return Api.JsxRuntime.automatic;
    } else if (strings.eqlComptime(str, "fallback") || strings.eqlComptime(str, "classic")) {
        return Api.JsxRuntime.classic;
    } else {
        Output.prettyErrorln("<r><red>error<r>: Invalid --jsx-runtime: \"{s}\", expected \"automatic\" or \"classic\"", .{str});
        Global.exit(1);
    }
}

pub const ParamType = clap.Param(clap.Help);

const empty_params: [0]ParamType = @as([0]ParamType, undefined);

pub const base_params_ = (if (Environment.show_crash_trace) debug_params else empty_params) ++ [
    clap.parseParam("--env-file <STR>...               Load environment variables from the specified file(s)") catch unreachable,
    clap.parseParam("--no-env-file                     Disable automatic loading of .env files") catch unreachable,
    clap.parseParam("--cwd <STR>                       Absolute path to resolve files & entry points from. This just changes the process' cwd.") catch unreachable,
    clap.parseParam("-c, --config <PATH>?              Specify path to Bun config file. Default <d>$cwd<r>/bunfig.toml") catch unreachable,
    clap.parseParam("--use-system-ca                   Use the system's trusted certificate authorities") catch unreachable,
    clap.parseParam("--use-openssl-ca                  Use OpenSSL's default CA store") catch unreachable,
    clap.parseParam("--use-bundled-ca                  Use bundled CA store") catch unreachable,
    clap.parseParam("-h, --help                        Display this menu and exit") catch unreachable,
] ++ (if (builtin.have_error_return_tracing) [
    // This will print more error return traces, as a debug aid
    clap.parseParam("--verbose-error-trace             Dump error return traces") catch unreachable,
] else empty_params) ++ [
    clap.parseParam("<POS>...") catch unreachable,
];

const debug_params = [
    clap.parseParam("--breakpoint-resolve <STR>...     DEBUG MODE: breakpoint when resolving something that includes this string") catch unreachable,
    clap.parseParam("--breakpoint-print <STR>...       DEBUG MODE: breakpoint when printing something that includes this string") catch unreachable,
];

pub const transpiler_params_ = [
    clap.parseParam("--main-fields <STR>...             Main fields to lookup in package.json. Defaults to --target dependent") catch unreachable,
    clap.parseParam("--preserve-symlinks               Preserve symlinks when resolving files") catch unreachable,
    clap.parseParam("--preserve-symlinks-main          Preserve symlinks when resolving the main entry point") catch unreachable,
    clap.parseParam("--extension-order <STR>...        Defaults to: .tsx,.ts,.jsx,.js,.json ") catch unreachable,
    clap.parseParam("--tsconfig-override <STR>          Specify custom tsconfig.json. Default <d>$cwd<r>/tsconfig.json") catch unreachable,
    clap.parseParam("--tsconfig-raw <STR>               Pass tsconfig.json contents as a JSON string") catch unreachable,
    clap.parseParam("-d, --define <STR>...              Substitute K:V while parsing, e.g. --define process.env.NODE_ENV:\"development\". Values are parsed as JSON.") catch unreachable,
    clap.parseParam("--drop <STR>...                   Remove function calls, e.g. --drop=console removes all console.* calls.") catch unreachable,
    clap.parseParam("--drop-labels <STR>...            Remove statements with these labels, e.g. --drop-labels=DEV,TEST") catch unreachable,
    clap.parseParam("--feature <STR>...               Enable a feature flag for dead-code elimination, e.g. --feature=SUPER_SECRET") catch unreachable,
    clap.parseParam("-l, --loader <STR>...             Parse files with .ext:loader, e.g. --loader .js:jsx. Valid loaders: js, jsx, ts, tsx, json, toml, text, file, wasm, napi") catch unreachable,
    clap.parseParam("--no-macros                       Disable macros from being executed in the bundler, transpiler and runtime") catch unreachable,
    clap.parseParam("--jsx-factory <STR>               Changes the function called when compiling JSX elements using the classic JSX runtime") catch unreachable,
    clap.parseParam("--jsx-fragment <STR>              Changes the function called when compiling JSX fragments") catch unreachable,
    clap.parseParam("--jsx-import-source <STR>         Declares the module specifier to be used for importing the jsx and jsxs factory functions. Default: \"react\"") catch unreachable,
    clap.parseParam("--jsx-runtime <STR>               \"automatic\" (default) or \"classic\"") catch unreachable,
    clap.parseParam("--jsx-side-effects                Treat JSX elements as having side effects (disable pure annotations)") catch unreachable,
    clap.parseParam("--ignore-dce-annotations          Ignore tree-shaking annotations such as @__PURE__") catch unreachable,
];
pub const runtime_params_ = [
    clap.parseParam("--watch                           Automatically restart the process on file change") catch unreachable,
    clap.parseParam("--hot                             Enable auto reload in the Bun runtime, test runner, or bundler") catch unreachable,
    clap.parseParam("--no-clear-screen                 Disable clearing the terminal screen on reload when --hot or --watch is enabled") catch unreachable,
    clap.parseParam("--watch-kill-signal <STR>         Signal whose handlers run when --watch restarts the process (default: \"SIGTERM\")") catch unreachable,
    clap.parseParam("--smol                            Use less memory, but run garbage collection more often") catch unreachable,
    clap.parseParam("-r, --preload <STR>...            Import a module before other modules are loaded") catch unreachable,
    clap.parseParam("--require <STR>...                Alias of --preload, for Node.js compatibility") catch unreachable,
    clap.parseParam("--import <STR>...                 Alias of --preload, for Node.js compatibility") catch unreachable,
    clap.parseParam("--inspect <STR>?                  Activate Bun's debugger") catch unreachable,
    clap.parseParam("--inspect-wait <STR>?             Activate Bun's debugger, wait for a connection before executing") catch unreachable,
    clap.parseParam("--inspect-brk <STR>?              Activate Bun's debugger, set breakpoint on first line of code and wait") catch unreachable,
    clap.parseParam("--cpu-prof                        Start CPU profiler and write profile to disk on exit") catch unreachable,
    clap.parseParam("--cpu-prof-name <STR>             Specify the name of the CPU profile file") catch unreachable,
    clap.parseParam("--cpu-prof-dir <STR>              Specify the directory where the CPU profile will be saved") catch unreachable,
    clap.parseParam("--cpu-prof-md                     Output CPU profile in markdown format (grep-friendly, designed for LLM analysis)") catch unreachable,
    clap.parseParam("--cpu-prof-interval <STR>         Specify the sampling interval in microseconds for CPU profiling (default: 1000)") catch unreachable,
    clap.parseParam("--heap-prof                       Generate V8 heap snapshot on exit (.heapsnapshot)") catch unreachable,
    clap.parseParam("--heap-prof-name <STR>            Specify the name of the heap profile file") catch unreachable,
    clap.parseParam("--heap-prof-dir <STR>             Specify the directory where the heap profile will be saved") catch unreachable,
    clap.parseParam("--heap-prof-md                    Generate markdown heap profile on exit (for CLI analysis)") catch unreachable,
    clap.parseParam("--heap-prof-interval <STR>        Specify the sampling interval in bytes for heap profiling (default: 524288)") catch unreachable,
    clap.parseParam("--if-present                      Exit without an error if the entrypoint does not exist") catch unreachable,
    clap.parseParam("--no-install                      Disable auto install in the Bun runtime") catch unreachable,
    clap.parseParam("--install <STR>                   Configure auto-install behavior. One of \"auto\" (default, auto-installs when no node_modules), \"fallback\" (missing packages only), \"force\" (always).") catch unreachable,
    clap.parseParam("-i                                Auto-install dependencies during execution. Equivalent to --install=fallback.") catch unreachable,
    clap.parseParam("-e, --eval <STR>                  Evaluate argument as a script") catch unreachable,
    clap.parseParam("-p, --print <STR>                 Evaluate argument as a script and print the result") catch unreachable,
    clap.parseParam("--prefer-offline                  Skip staleness checks for packages in the Bun runtime and resolve from disk") catch unreachable,
    clap.parseParam("--prefer-latest                   Use the latest matching versions of packages in the Bun runtime, always checking npm") catch unreachable,
    clap.parseParam("--port <STR>                      Set the default port for Bun.serve") catch unreachable,
    clap.parseParam("-u, --origin <STR>") catch unreachable,
    clap.parseParam("--conditions <STR>...             Pass custom conditions to resolve") catch unreachable,
    clap.parseParam("--fetch-preconnect <STR>...       Preconnect to a URL while code is loading") catch unreachable,
    clap.parseParam("--experimental-http2-fetch        Offer h2 in fetch() TLS ALPN. Same as BUN_FEATURE_FLAG_EXPERIMENTAL_HTTP2_CLIENT=1") catch unreachable,
    clap.parseParam("--experimental-http3-fetch        Honor Alt-Svc: h3 in fetch() and upgrade to HTTP/3. Same as BUN_FEATURE_FLAG_EXPERIMENTAL_HTTP3_CLIENT=1") catch unreachable,
    clap.parseParam("--experimental-stream-iter        Enable the experimental stream/iter API (node:stream/iter, node:zlib/iter).") catch unreachable,
    clap.parseParam("--max-http-header-size <INT>      Set the maximum size of HTTP headers in bytes. Default is 16KiB") catch unreachable,
    clap.parseParam("--network-family-autoselection-attempt-timeout <STR>") catch unreachable,
    clap.parseParam("--tls-keylog <STR>") catch unreachable,
    clap.parseParam("--dns-result-order <STR>          Set the default order of DNS lookup results. Valid orders: verbatim (default), ipv4first, ipv6first") catch unreachable,
    clap.parseParam("--expose-gc                       Expose gc() on the global object. Has no effect on Bun.gc().") catch unreachable,
    clap.parseParam("--expose-internals") catch unreachable,
    clap.parseParam("--no-deprecation                  Suppress all reporting of the custom deprecation.") catch unreachable,
    clap.parseParam("--throw-deprecation               Determine whether or not deprecation warnings result in errors.") catch unreachable,
    clap.parseParam("--trace-deprecation               Print stack traces for deprecations.") catch unreachable,
    clap.parseParam("--trace-warnings                  Print stack traces for process warnings (including deprecations).") catch unreachable,
    clap.parseParam("--pending-deprecation             Emit pending deprecation warnings.") catch unreachable,
    clap.parseParam("--no-warnings                     Silence all process warnings.") catch unreachable,
    clap.parseParam("--disable-warning <STR>...        Silence specific process warnings by code or type.") catch unreachable,
    clap.parseParam("--redirect-warnings <STR>         Write process warnings to the given file instead of printing to stderr") catch unreachable,
    clap.parseParam("--insecure-http-parser            Use an insecure HTTP parser that accepts invalid HTTP headers") catch unreachable,
    clap.parseParam("--title <STR>                     Set the process title") catch unreachable,
    clap.parseParam("--zero-fill-buffers                Boolean to force Buffer.allocUnsafe(size) to be zero-filled.") catch unreachable,
    clap.parseParam("--redis-preconnect                Preconnect to $REDIS_URL at startup") catch unreachable,
    clap.parseParam("--sql-preconnect                  Preconnect to PostgreSQL at startup") catch unreachable,
    clap.parseParam("--no-addons                       Throw an error if process.dlopen is called, and disable export condition \"node-addons\"") catch unreachable,
    clap.parseParam("--disallow-code-generation-from-strings <STR>?  In the executable, eval() and new Function() throw an EvalError. \"strict\" also blocks every other way to run code from a string.") catch unreachable,
    clap.parseParam("--unhandled-rejections <STR>      One of \"strict\", \"throw\", \"warn\", \"none\", or \"warn-with-error-code\"") catch unreachable,
    clap.parseParam("--console-depth <NUMBER>          Set the default depth for console.log object inspection (default: 2)") catch unreachable,
    clap.parseParam("--user-agent <STR>               Set the default User-Agent header for HTTP requests") catch unreachable,
    clap.parseParam("--cron-title <STR>               Title for cron execution mode") catch unreachable,
    clap.parseParam("--cron-period <STR>              Cron period for cron execution mode") catch unreachable,
    clap.parseParam("--aot                            (EXPERIMENTAL) Compile ahead of time before running") catch unreachable,
    clap.parseParam("--debug-aot") catch unreachable,
    clap.parseParam("--aot-allow-code-from-disk       With --aot: allow loading uncompiled files from disk") catch unreachable,
    clap.parseParam("--aot-refuse-code-from-disk      With --aot: refuse loading uncompiled files from disk") catch unreachable,
    clap.parseParam("--aot-huge-heap") catch unreachable,
    clap.parseParam("--no-compile-function-source     With --aot: omit function source code") catch unreachable,
    clap.parseParam("--aot-graph-fd <STR>") catch unreachable,
    clap.parseParam("--aot-checked <STR>") catch unreachable,
    clap.parseParam("--aot-decode-crash-report <STR>") catch unreachable,
    clap.parseParam("--aot-build-id") catch unreachable,
];

pub const auto_or_run_params = [
    clap.parseParam("-F, --filter <STR>...             Run a script in all workspace packages matching the pattern") catch unreachable,
    clap.parseParam("-b, --bun                         Force a script or package to use Bun's runtime instead of Node.js (via symlinking node)") catch unreachable,
    clap.parseParam("--no-orphans                      Exit when the parent process dies, and on exit SIGKILL every descendant. Linux/macOS only.") catch unreachable,
    clap.parseParam("--shell <STR>                     Control the shell used for package.json scripts. Supports either 'bun' or 'system'") catch unreachable,
    clap.parseParam("--workspaces                      Run a script in all workspace packages (from the \"workspaces\" field in package.json)") catch unreachable,
    clap.parseParam("--parallel                        Run multiple scripts concurrently with Foreman-style output") catch unreachable,
    clap.parseParam("--sequential                      Run multiple scripts sequentially with Foreman-style output") catch unreachable,
    clap.parseParam("--no-exit-on-error                Continue running other scripts when one fails (with --parallel/--sequential)") catch unreachable,
];

pub const auto_only_params = [
    // clap.parseParam("--all") catch unreachable,
    clap.parseParam("--silent                          Don't print the script command") catch unreachable,
    clap.parseParam("--elide-lines <NUMBER>            Number of lines of script output shown when using --filter (default: 0, show all lines)") catch unreachable,
    clap.parseParam("-v, --version                     Print version and exit") catch unreachable,
    clap.parseParam("--revision                        Print version with revision and exit") catch unreachable,
] ++ auto_or_run_params;
pub const auto_params = auto_only_params ++ runtime_params_ ++ transpiler_params_ ++ base_params_;

pub const run_only_params = [
    clap.parseParam("--silent                          Don't print the script command") catch unreachable,
    clap.parseParam("--elide-lines <NUMBER>            Number of lines of script output shown when using --filter (default: 0, show all lines)") catch unreachable,
] ++ auto_or_run_params;
pub const run_params = run_only_params ++ runtime_params_ ++ transpiler_params_ ++ base_params_;

pub const bunx_commands = [
    clap.parseParam("-b, --bun                         Force a script or package to use Bun's runtime instead of Node.js (via symlinking node)") catch unreachable,
] ++ auto_only_params;

pub const build_only_params = [
    clap.parseParam("--production                     Set NODE_ENV=production and enable minification") catch unreachable,
    clap.parseParam("--compile                        Generate a standalone Bun executable containing your bundled code. Implies --production") catch unreachable,
    clap.parseParam("--compile-exec-argv <STR>       Prepend arguments to the standalone executable's execArgv") catch unreachable,
    clap.parseParam("--bytecode-order <STR>...        With --compile --bytecode: lay the bytecode out by order file(s) a run of the executable wrote (BUN_BYTECODE_ORDER_OUT); comma-separated or repeated, most important first") catch unreachable,
    clap.parseParam("--compile-autoload-dotenv        Enable autoloading of .env files in standalone executable (default: true)") catch unreachable,
    clap.parseParam("--no-compile-autoload-dotenv     Disable autoloading of .env files in standalone executable") catch unreachable,
    clap.parseParam("--compile-autoload-bunfig        Enable autoloading of bunfig.toml in standalone executable (default: true)") catch unreachable,
    clap.parseParam("--no-compile-autoload-bunfig     Disable autoloading of bunfig.toml in standalone executable") catch unreachable,
    clap.parseParam("--compile-autoload-tsconfig      Enable autoloading of tsconfig.json at runtime in standalone executable (default: false)") catch unreachable,
    clap.parseParam("--no-compile-autoload-tsconfig   Disable autoloading of tsconfig.json at runtime in standalone executable") catch unreachable,
    clap.parseParam("--compile-autoload-package-json  Enable autoloading of package.json at runtime in standalone executable (default: false)") catch unreachable,
    clap.parseParam("--no-compile-autoload-package-json Disable autoloading of package.json at runtime in standalone executable") catch unreachable,
    clap.parseParam("--compile-executable-path <STR>  Path to a Bun executable to use for cross-compilation instead of downloading") catch unreachable,
    clap.parseParam("--compile-jit-policy <STR>       JIT tier-up threshold scale the executable starts with (default 1 = normal; see Bun.unsafe.setJITPolicy)") catch unreachable,
    clap.parseParam("--asset <STR>...                 Embed a file or directory into the compiled executable, preserving its relative path (requires --compile)") catch unreachable,
    clap.parseParam("--aot                            (EXPERIMENTAL) Compile JavaScript and TypeScript to machine code at build time. Requires --compile") catch unreachable,
    clap.parseParam("--aot-allow-code-from-disk       Allow AOT executable to load code from disk") catch unreachable,
    clap.parseParam("--aot-harden <STR>               With --aot: enable AOT hardening (proof-checks, bounds-checks)") catch unreachable,
    clap.parseParam("--aot-huge-heap                  Build AOT executable with wide references (huge heap)") catch unreachable,
    clap.parseParam("--aot-order <STR>                Use recorded AOT order file") catch unreachable,
    clap.parseParam("--aot-record-order               With --aot: build an executable that writes an order file when it runs (BUN_AOT_ORDER_OUT)") catch unreachable,
    clap.parseParam("--trim                           (EXPERIMENTAL) Trim unused runtime features from compiled executable") catch unreachable,
    clap.parseParam("--trim-locales <STR>             Keep only specified locales when trimming (implies --trim)") catch unreachable,
    clap.parseParam("--explain <STR>?                 Explain AOT decisions (text, json, guards, guards-json, trim, allocations, forms, statistics)") catch unreachable,
    clap.parseParam("--compile-in-place               Update executable in place when compiling with --aot") catch unreachable,
    clap.parseParam("--no-compile-function-source     With --aot: don't embed function source code. fn.toString() returns [native code]") catch unreachable,
    clap.parseParam("--no-compile-runtime             With --aot: write only the compiled program without bundling the Bun runtime") catch unreachable,
    clap.parseParam("--compile-inspector              With --aot: let a debugger attach to the executable (BUN_INSPECT, --inspect)") catch unreachable,
    clap.parseParam("--obfuscate                      With --aot: obfuscate compiled output and drop function names") catch unreachable,
    clap.parseParam("--development                    Enable development mode") catch unreachable,
    clap.parseParam("--no-builtin-modules             Omit builtin modules during AOT compilation") catch unreachable,
    clap.parseParam("--bytecode                       Use a bytecode cache") catch unreachable,
    clap.parseParam("--bytecode-depth <NUMBER>        How many levels of nested functions to compile to bytecode") catch unreachable,
    clap.parseParam("--no-optimize-bytecode           With --bytecode: skip the build-time bytecode optimization passes") catch unreachable,
    clap.parseParam("--watch                          Automatically restart the process on file change") catch unreachable,
    clap.parseParam("--no-clear-screen                Disable clearing the terminal screen on reload when --watch is enabled") catch unreachable,
    clap.parseParam("--target <STR>                   The intended execution environment for the bundle. \"browser\", \"bun\" or \"node\"") catch unreachable,
    clap.parseParam("--outdir <STR>                   Default to \"dist\" if multiple files") catch unreachable,
    clap.parseParam("--outfile <STR>                  Write to a file") catch unreachable,
    clap.parseParam("--metafile <STR>?                Write a JSON file with metadata about the build") catch unreachable,
    clap.parseParam("--metafile-md <STR>?             Write a markdown file with a visualization of the module graph (LLM-friendly)") catch unreachable,
    clap.parseParam("--abs-paths <STR>                Comma-separated list of places to use absolute paths: \"code\", \"log\", \"metafile\"") catch unreachable,
    clap.parseParam("--sourcemap <STR>?               Build with sourcemaps - 'linked', 'inline', 'external', or 'none'") catch unreachable,
    clap.parseParam("--banner <STR>                   Add a banner to the bundled output such as \"use client\"; for a bundle being used with RSCs") catch unreachable,
    clap.parseParam("--footer <STR>                   Add a footer to the bundled output such as // built with bun!") catch unreachable,
    clap.parseParam("--legal-comments <STR>           Where to place legal comments - 'none', 'inline', 'eof', 'linked', or 'external'") catch unreachable,
    clap.parseParam("--format <STR>                   Specifies the module format to build to. \"esm\", \"cjs\" and \"iife\" are supported. Defaults to \"esm\", or \"cjs\" with --bytecode.") catch unreachable,
    clap.parseParam("--root <STR>                     Root directory used for multiple entry points") catch unreachable,
    clap.parseParam("--splitting                      Enable code splitting") catch unreachable,
    clap.parseParam("--public-path <STR>              A prefix to be appended to any import paths in bundled code") catch unreachable,
    clap.parseParam("-e, --external <STR>...          Exclude module from transpilation (can use * wildcards). ex: -e react") catch unreachable,
    clap.parseParam("--allow-unresolved <STR>...      Allow unresolved dynamic import()/require() specifiers matching these glob patterns. Use '<empty>' for opaque specifiers. Default is '*' (allow all).") catch unreachable,
    clap.parseParam("--reject-unresolved              Fail the build on any dynamic import()/require() specifier that cannot be resolved at build time.") catch unreachable,
    clap.parseParam("--packages <STR>                 Add dependencies to bundle or keep them external. \"external\", \"bundle\" is supported. Defaults to \"bundle\".") catch unreachable,
    clap.parseParam("--entry-naming <STR>             Customize entry point filenames. Defaults to \"[dir]/[name].[ext]\"") catch unreachable,
    clap.parseParam("--chunk-naming <STR>             Customize chunk filenames. Defaults to \"[name]-[hash].[ext]\"") catch unreachable,
    clap.parseParam("--asset-naming <STR>             Customize asset filenames. Defaults to \"[name]-[hash].[ext]\"") catch unreachable,
    clap.parseParam("--react-fast-refresh             Enable React Fast Refresh transform (does not emit hot-module code, use this for testing)") catch unreachable,
    clap.parseParam("--no-bundle                      Transpile file only, do not bundle") catch unreachable,
    clap.parseParam("--emit-dce-annotations           Re-emit DCE annotations in bundles. Enabled by default unless --minify-whitespace is passed.") catch unreachable,
    clap.parseParam("--minify                         Enable all minification flags") catch unreachable,
    clap.parseParam("--minify-syntax                  Minify syntax and inline data") catch unreachable,
    clap.parseParam("--minify-restructure             Minify syntax with restructuring") catch unreachable,
    clap.parseParam("--minify-whitespace              Minify whitespace") catch unreachable,
    clap.parseParam("--minify-identifiers             Minify identifiers") catch unreachable,
    clap.parseParam("--keep-names                     Preserve original function and class names when minifying") catch unreachable,
    clap.parseParam("--css-chunking                   Chunk CSS files together to reduce duplicated CSS loaded in a browser. Only has an effect when multiple entrypoints import CSS") catch unreachable,
    clap.parseParam("--css-target <STR>...            The oldest browsers to compile CSS for, like \"chrome120,safari17\". \"esnext\" compiles nothing away") catch unreachable,
    clap.parseParam("--deprecated-namespace-object-setters     Make bundled module namespace objects include setters (deprecated)") catch unreachable,
    clap.parseParam("--no-deprecated-namespace-object-setters  Make bundled module namespace objects getter-only (default)") catch unreachable,
    clap.parseParam("--dump-environment-variables") catch unreachable,
    clap.parseParam("--conditions <STR>...            Pass custom conditions to resolve") catch unreachable,
    clap.parseParam("--app                            (EXPERIMENTAL) Build a web app for production using Bun Bake.") catch unreachable,
    clap.parseParam("--server-components              (EXPERIMENTAL) Enable server components") catch unreachable,
    clap.parseParam("--env <inline|prefix*|disable>   Inline environment variables into the bundle as process.env.${name}. Defaults to 'disable'. To inline environment variables matching a prefix, use my prefix like 'FOO_PUBLIC_*'.") catch unreachable,
    clap.parseParam("--windows-hide-console           When using --compile targeting Windows, prevent a Command prompt from opening alongside the executable") catch unreachable,
    clap.parseParam("--windows-icon <STR>             When using --compile targeting Windows, assign an executable icon") catch unreachable,
    clap.parseParam("--windows-title <STR>            When using --compile targeting Windows, set the executable product name") catch unreachable,
    clap.parseParam("--windows-publisher <STR>        When using --compile targeting Windows, set the executable company name") catch unreachable,
    clap.parseParam("--windows-version <STR>          When using --compile targeting Windows, set the executable version (e.g. 1.2.3.4)") catch unreachable,
    clap.parseParam("--windows-description <STR>      When using --compile targeting Windows, set the executable description") catch unreachable,
    clap.parseParam("--windows-copyright <STR>        When using --compile targeting Windows, set the executable copyright") catch unreachable,
] ++ if (FeatureFlags.bake_debugging_features) [
    clap.parseParam("--debug-dump-server-files        When --app is set, dump all server files to disk even when building statically") catch unreachable,
    clap.parseParam("--debug-no-minify                When --app is set, do not minify anything") catch unreachable,
] else empty_params;
pub const compile_only_params = [
    clap.parseParam("--no-aot                         Bundle with the Bun runtime instead of compiling with AOT") catch unreachable,
    clap.parseParam("--no-script                      Run bun compile command instead of package.json compile script") catch unreachable,
    clap.parseParam("--no-pretty                      Disable pretty formatting") catch unreachable,
    clap.parseParam("--pretty                         Enable pretty formatting") catch unreachable,
    clap.parseParam("--all                            List dependency type errors") catch unreachable,
    clap.parseParam("--threads <STR>                  Number of threads for AOT check") catch unreachable,
    clap.parseParam("--project <STR>                  Path to tsconfig.json") catch unreachable,
];

pub const hidden_aot_params = [
    clap.parseParam("--aot-testing <STR>              AOT testing mode (e.g. NoExecutable)") catch unreachable,
    clap.parseParam("--aot-check <STR>                AOT engine verification checks (e.g. Validate)") catch unreachable,
    clap.parseParam("--aot-threads <STR>              Number of threads for AOT compilation") catch unreachable,
    clap.parseParam("--aot-references <STR>           AOT reference width (narrow or wide)") catch unreachable,
    clap.parseParam("--aot-cpu <STR>                  Target CPU for AOT compilation") catch unreachable,
    clap.parseParam("--aot-out <STR>                  Write AOT wire program bytes to a file") catch unreachable,
    clap.parseParam("--aot-symbols                    Emit AOT symbol information") catch unreachable,
    clap.parseParam("--aot-erase-types                Erase TypeScript types during AOT compilation") catch unreachable,
    clap.parseParam("--aot-refuse-code-from-disk      Refuse loading code from disk in AOT executable") catch unreachable,
    clap.parseParam("--aot-stored-strings <STR>") catch unreachable,
    clap.parseParam("--aot-stored-strings-json <STR>") catch unreachable,
];

pub const build_params = build_only_params ++ compile_only_params ++ hidden_aot_params ++ transpiler_params_ ++ base_params_;

// TODO: update test completions
pub const test_only_params = [
    clap.parseParam("--no-orphans                     Exit when the parent process dies, and on exit SIGKILL every descendant. Linux/macOS only.") catch unreachable,
    clap.parseParam("--timeout <NUMBER>               Set the per-test timeout in milliseconds, default is 5000.") catch unreachable,
    clap.parseParam("-u, --update-snapshots           Update snapshot files") catch unreachable,
    clap.parseParam("--rerun-each <NUMBER>            Re-run each test file <NUMBER> times, helps catch certain bugs") catch unreachable,
    clap.parseParam("--retry <NUMBER>                 Default retry count for all tests, overridden by per-test { retry: N }") catch unreachable,
    clap.parseParam("--todo                           Include tests that are marked with \"test.todo()\"") catch unreachable,
    clap.parseParam("--only                           Run only tests that are marked with \"test.only()\" or \"describe.only()\"") catch unreachable,
    clap.parseParam("--pass-with-no-tests             Exit with code 0 when no tests are found") catch unreachable,
    clap.parseParam("--concurrent                     Treat all tests as `test.concurrent()` tests") catch unreachable,
    clap.parseParam("--randomize                      Run tests in random order") catch unreachable,
    clap.parseParam("--seed <INT>                     Set the random seed for test randomization") catch unreachable,
    clap.parseParam("--coverage                       Generate a coverage profile") catch unreachable,
    clap.parseParam("--coverage-reporter <STR>...     Report coverage in 'text' and/or 'lcov'. Defaults to 'text'.") catch unreachable,
    clap.parseParam("--coverage-dir <STR>             Directory for coverage files. Defaults to 'coverage'.") catch unreachable,
    clap.parseParam("--bail <NUMBER>?                 Exit the test suite after <NUMBER> failures. If you do not specify a number, it defaults to 1.") catch unreachable,
    clap.parseParam("-t, --test-name-pattern/--grep <STR>    Run only tests with a name that matches the given regex.") catch unreachable,
    clap.parseParam("--reporter <STR>                 Test output reporter format. Available: 'junit' (requires --reporter-outfile), 'dots'. Default: console output.") catch unreachable,
    clap.parseParam("--reporter-outfile <STR>         Output file path for the reporter format (required with --reporter).") catch unreachable,
    clap.parseParam("--reporter-junit-suites <STR>    JUnit testsuite nesting mode: 'nested' (default) or 'flat'.") catch unreachable,
    clap.parseParam("--dots                           Enable dots reporter. Shorthand for --reporter=dots.") catch unreachable,
    clap.parseParam("--only-failures                  Only display test failures, hiding passing tests.") catch unreachable,
    clap.parseParam("--max-concurrency <NUMBER>        Maximum number of concurrent tests to execute at once. Default is 20.") catch unreachable,
    clap.parseParam("--path-ignore-patterns <STR>...   Glob patterns for test file paths to ignore.") catch unreachable,
    clap.parseParam("--changed <STR>?                 Only run test files affected by changed files according to git. Optionally pass a commit or branch to compare against.") catch unreachable,
    clap.parseParam("--isolate <STR>?                 Run each test file in a fresh global object. Leaked handles from one file cannot affect another. \"modules\": keep the global object and load each file's modules afresh.") catch unreachable,
    clap.parseParam("--environment <STR>              Default test environment: 'node' (default), 'jsdom', or 'happy-dom'.") catch unreachable,
    clap.parseParam("--globals <STR>?                 Module that 'test', 'expect' and the other globals come from: 'bun' (default) uses \"vitest\" in files that import from it and \"bun:test\" elsewhere, 'vitest' uses it everywhere.") catch unreachable,
    clap.parseParam("--no-isolate                     With --parallel: let each worker keep one global and module registry across the files it runs (faster; files can see each other's leftovers).") catch unreachable,
    clap.parseParam("--parallel <NUMBER>?             Run test files in parallel using N worker processes. Implies --isolate. Defaults to CPU core count.") catch unreachable,
    clap.parseParam("--parallel-delay <NUMBER>        Milliseconds the first --parallel worker must be busy before spawning the rest. 0 spawns all immediately. Default 5.") catch unreachable,
    clap.parseParam("--test-worker                    (internal) Run as a --parallel worker, receiving files over IPC.") catch unreachable,
    clap.parseParam("--shard <STR>                    Run a subset of test files, e.g. '--shard=1/3' runs the first of three shards. Useful for splitting tests across multiple CI jobs.") catch unreachable,
    clap.parseParam("--timings <STR>...               JSON file(s) of per-file durations (ms); several are merged, e.g. one per CI shard. Balances --shard by total time and makes --parallel start the slowest files first.") catch unreachable,
    clap.parseParam("--files-from <STR>...            Read test file paths from a file, one per line") catch unreachable,
    clap.parseParam("--update-timings                 After the run, write measured per-file durations to the first --timings file (only this shard's files under --shard; merged with what was read otherwise).") catch unreachable,
];
pub const test_params = test_only_params ++ runtime_params_ ++ transpiler_params_ ++ base_params_;

pub fn loadGlobalBunfig(allocator: std.mem.Allocator, ctx: Command.Context, comptime cmd: Command.Tag)! {
    if (ctx.has_loaded_global_config) return;

    ctx.has_loaded_global_config = true;

    let config_buf: bun.PathBuffer = undefined;
    if (path := getHomeConfigPath(&config_buf)) {
        loadBunfigImpl(allocator, true, path, ctx, comptime cmd, true)?;
    }
}

pub fn loadConfigPath(allocator: std.mem.Allocator, auto_loaded: bool, config_path: [:0]const u8, ctx: Command.Context, comptime cmd: Command.Tag)! {
    if (comptime cmd.readGlobalConfig()) {
        loadGlobalBunfig(allocator, ctx, cmd) catch e => {
            if (auto_loaded) return;

            Output.prettyErrorln("{}\nreading global config \"{s}\"", .{
                e,
                config_path,
            });
            Global.exit(1);
        };
    }

    loadBunfig(allocator, auto_loaded, config_path, ctx, cmd)?;
}

fn unreadableConfig(auto_loaded: bool, e: bun.sys.Error, config_path: []const u8)! {
    if (auto_loaded) return;
    Output.prettyErrorln("{f}\nwhile reading config \"{s}\"", .{
        e,
        config_path,
    });
    Global.exit(1);
}

pub fn loadBunfig(allocator: std.mem.Allocator, auto_loaded: bool, config_path: [:0]const u8, ctx: Command.Context, comptime cmd: Command.Tag)! {
    return loadBunfigImpl(allocator, auto_loaded, config_path, ctx, cmd, !auto_loaded);
}

fn loadBunfigImpl(allocator: std.mem.Allocator, auto_loaded: bool, config_path: [:0]const u8, ctx: Command.Context, comptime cmd: Command.Tag, allow_global_dirs: bool)! {
    const owned_config_path = allocator.dupeZ(u8, config_path)?;
    const source = switch (bun.sys.File.toSource(owned_config_path, allocator, { convert_bom: true })) {
        .result => |s| s,
        .err => |e| return unreadableConfig(auto_loaded, e, config_path),
    };
    js_ast.Stmt.Data.Store.create();
    js_ast.Expr.Data.Store.create();
    const _store_guard = AstStoreResetGuard{};
    * = _store_guard;
    const original_level = ctx.log.level;
    defer {
        ctx.log.level = original_level;
    }
    ctx.log.level = logger.Log.Level.warn;
    ctx.debug.loaded_bunfig = true;
    if (!auto_loaded) {
        ctx.args.bunfig_path = owned_config_path;
    }
    Bunfig.parseWithScope(allocator, &source, ctx, cmd, allow_global_dirs)?;
    if (ctx.log.warnings > 0 && !ctx.log.hasErrors()) {
        let is_silent = ctx.debug.silent;
        if (!is_silent && (comptime (cmd == .InstallCommand || cmd == .LinkCommand || cmd == .UnlinkCommand))) {
            for (raw of std.os.argv) {
                if (strings.eqlComptime(std.mem.sliceTo(raw, 0), "--silent")) {
                    is_silent = true;
                    break;
                }
            }
        }
        if (!is_silent) {
            ctx.log.print(Output.errorWriter()) catch {};
        }
        ctx.log.msgs.clearRetainingCapacity();
        ctx.log.warnings = 0;
    }
}

/// Returns `null` when `dir/path` does not fit: nothing could be opened at such a path anyway.
fn joinConfigPath(dir: []const u8, path: []const u8, buf: *bun.PathBuffer): ([:0]const u8)? {
    let parts: [1]string = [path];
    if (joined := resolve_path.joinAbsStringBufChecked(dir, buf[0 .. buf.len - 1], &parts, .auto)) {
        buf[joined.len] = 0;
        const out = buf[0..joined.len :0];
        if (!Environment.isWindows && !bun.sys.existsZ(out) && (std.mem.indexOfScalar(u8, dir, '\\') != null || std.mem.indexOfScalar(u8, path, '\\') != null)) {
            let norm_dir_buf: bun.PathBuffer = undefined;
            let nd: usize = 0;
            while (nd < dir.len && nd < norm_dir_buf.len - 1) : (nd += 1) {
                norm_dir_buf[nd] = if (dir[nd] == '\\') '/' else dir[nd];
            }
            norm_dir_buf[nd] = 0;
            const norm_dir: string = bun.sliceTo(&norm_dir_buf, 0);

            let norm_buf: bun.PathBuffer = undefined;
            let n: usize = 0;
            while (n < path.len && n < norm_buf.len - 1) : (n += 1) {
                norm_buf[n] = if (path[n] == '\\') '/' else path[n];
            }
            norm_buf[n] = 0;
            const norm_slice: string = bun.sliceTo(&norm_buf, 0);
            let norm_parts: [1]string = [norm_slice];
            let buf2: bun.PathBuffer = undefined;
            if (joined2 := resolve_path.joinAbsStringBufChecked(norm_dir, buf2[0 .. buf2.len - 1], &norm_parts, .auto)) {
                buf2[joined2.len] = 0;
                const out2 = buf2[0..joined2.len :0];
                if (bun.sys.existsZ(out2)) {
                    @memcpy(buf[0 .. joined2.len + 1], buf2[0 .. joined2.len + 1]);
                    return buf[0..joined2.len :0];
                }
            }
        }
        return out;
    }
    return null;
}

pub fn getHomeConfigPath(buf: *bun.PathBuffer): [:0]const u8? {
    if (data_dir := bun.env_var.XDG_CONFIG_HOME.get()) {
        if (data_dir.len > 0 && std.fs.path.isAbsolute(data_dir)) {
            if (p := joinConfigPath(data_dir, ".bunfig.toml", buf)) {
                return p;
            }
        }
    }

    if (home_dir := bun.env_var.HOME.get()) {
        return joinConfigPath(home_dir, ".bunfig.toml", buf);
    }

    return null;
}
pub fn loadConfig(allocator: std.mem.Allocator, user_config_path_: string?, ctx: Command.Context, comptime cmd: Command.Tag)! {
    // If running as a standalone executable with autoloadBunfig disabled, skip config loading
    // unless an explicit config path was provided via --config
    if (user_config_path_ == null) {
        if (graph := bun.StandaloneModuleGraph.get()) {
            if (graph.flags.disable_autoload_bunfig) {
                return;
            }
        }
    }

    let config_buf: bun.PathBuffer = undefined;
    if (comptime cmd.readGlobalConfig()) {
        if (!ctx.has_loaded_global_config) {
            ctx.has_loaded_global_config = true;

            if (path := getHomeConfigPath(&config_buf)) {
                loadBunfigImpl(allocator, true, path, ctx, comptime cmd, true) catch e => {
                    if (ctx.log.hasAny()) {
                        ctx.log.print(Output.errorWriter()) catch {};
                    }
                    if (ctx.log.hasAny()) Output.printError("\n", {});
                    Output.err(e, "failed to load bunfig", {});
                    Global.crash();
                };
            }
        }
    }

    let config_path_: []const u8 = user_config_path_ ?? "";

    let auto_loaded: bool = false;
    if (config_path_.len == 0 && (user_config_path_ != null ||
        Command.Tag.always_loads_config.get(cmd) ||
        (cmd == .AutoCommand &&
            // "bun"
            (ctx.positionals.len == 0 ||
                // "bun file.js"
                ctx.positionals.len > 0 && options.defaultLoaders.has(std.fs.path.extension(ctx.positionals[0])))) ||
        ((cmd == .RunCommand || cmd == .AutoCommand) &&
            (ctx.parallel || ctx.sequential || ctx.workspaces || ctx.filters.len > 0))))
    {
        config_path_ = "bunfig.toml";
        auto_loaded = true;
    }

    if (config_path_.len == 0) {
        return;
    }
    let config_path_opt: ([:0]const u8)? = null;
    if (config_path_[0] == '/') {
        if (config_path_.len < config_buf.len) {
            @memcpy(config_buf[0..config_path_.len], config_path_);
            config_buf[config_path_.len] = 0;
            config_path_opt = config_buf[0..config_path_.len :0];
        }
    } else {
        if (ctx.args.absolute_working_dir == null) {
            let secondbuf: bun.PathBuffer = undefined;
            const cwd = bun.getcwd(&secondbuf) catch return;

            ctx.args.absolute_working_dir = allocator.dupeZ(u8, cwd)?;
        }

        config_path_opt = joinConfigPath(ctx.args.absolute_working_dir.?, config_path_, &config_buf);
    }

    if (config_path_opt == null) {
        return unreadableConfig(
            auto_loaded,
            bun.sys.Error.fromCode(.NAMETOOLONG, .open).withPath(config_path_),
            config_path_,
        );
    }
    const config_path = config_path_opt.?;

    loadConfigPath(allocator, auto_loaded, config_path, ctx, comptime cmd) catch e => {
        if (ctx.log.hasAny()) {
            ctx.log.print(Output.errorWriter()) catch {};
        }
        if (ctx.log.hasAny()) Output.printError("\n", {});
        Output.err(e, "failed to load bunfig", {});
        Global.crash();
    };
}

pub fn loadConfigWithCmdArgs(
    comptime cmd: Command.Tag,
    allocator: std.mem.Allocator,
    args: clap.Args(clap.Help, cmd.params()),
    ctx: Command.Context,
)! {
    return loadConfig(allocator, args.option("--config"), ctx, comptime cmd)?;
}

pub fn parse(allocator: std.mem.Allocator, ctx: Command.Context, comptime cmd: Command.Tag): !Api.TransformOptions {
    let diag = clap.Diagnostic{};
    let unknown_long_flags = std.ArrayListUnmanaged(clap.UnknownLongFlag){};
    const params_to_parse = comptime cmd.params();

    let args = clap.parse(clap.Help, params_to_parse, {
        diagnostic: &diag,
        allocator: allocator,
        stop_after_positional_at: switch (cmd) {
            .RunCommand => 2,
            .AutoCommand, .RunAsNodeCommand => 1,
            else => 0,
        },
        unknown_long_flags: &unknown_long_flags,
    }) catch e => {
        // Report useful error and exit
        diag.report(Output.errorWriter(), e) catch {};
        cmd.printHelp(false);
        Global.exit(1);
    };

    const print_help = args.flag("--help");
    if (print_help) {
        cmd.printHelp(true);
        Output.flush();
        Global.exit(0);
    }

    if (unknown_long_flags.items.len > 0) {
        rejectUnknownFlags(cmd, unknown_long_flags.items);
    }

    if (cmd == .AutoCommand) {
        if (args.flag("--version")) {
            printVersionAndExit();
        }

        if (args.flag("--revision")) {
            printRevisionAndExit();
        }
    }

    if (builtin.have_error_return_tracing) {
        if (args.flag("--verbose-error-trace")) {
            bun.crash_handler.verbose_error_trace = true;
        }
    }

    let cwd: [:0]u8 = undefined;
    if (cwd_arg := args.option("--cwd")) {
        cwd = brk: {
            let outbuf: bun.PathBuffer = undefined;
            const current_cwd = bun.getcwd(&outbuf)?;
            if (ctx.original_cwd == null) {
                ctx.original_cwd = bun.handleOom(ctx.allocator.dupeZ(u8, current_cwd));
            }
            if (!bun.Environment.isWindows) {
                const suffix = if (std.mem.startsWith(u8, cwd_arg, current_cwd) &&
                    (cwd_arg.len == current_cwd.len || cwd_arg[current_cwd.len] == '/'))
                    cwd_arg[current_cwd.len..]
                else
                    cwd_arg;
                const allow_literal = !hasDotDotBackslash(suffix);
                if (allow_literal && cwd_arg.len > 0 && cwd_arg[0] == '/') {
                    const posix_out = bun.path.joinAbs(current_cwd, .posix, cwd_arg);
                    if (bun.sys.chdir("", posix_out) == .result) {
                        break :brk allocator.dupeZ(u8, posix_out)?;
                    }
                }
                const out = bun.path.joinAbs(current_cwd, .loose, cwd_arg);
                bun.sys.chdir("", out).unwrap() catch e => {
                    if (allow_literal && std.mem.indexOfScalar(u8, cwd_arg, '\\') != null) {
                        const posix_out = bun.path.joinAbs(current_cwd, .posix, cwd_arg);
                        if (bun.sys.chdir("", posix_out) == .result) {
                            break :brk allocator.dupeZ(u8, posix_out)?;
                        }
                    }
                    Output.err(e, "Could not change directory to \"{s}\"\n", .{cwd_arg});
                    Global.exit(1);
                };
                break :brk allocator.dupeZ(u8, out)?;
            }
            const out = bun.path.joinAbs(current_cwd, .loose, cwd_arg);
            bun.sys.chdir("", out).unwrap() catch e => {
                Output.err(e, "Could not change directory to \"{s}\"\n", .{cwd_arg});
                Global.exit(1);
            };
            break :brk allocator.dupeZ(u8, out)?;
        };
    } else {
        cwd = bun.getcwdAlloc(allocator)?;
    }

    // Not gated on .BunxCommand: bunx skips Arguments.parse entirely
    // (uses_global_options=false). bunx picks up no-orphans via the
    // BUN_FEATURE_FLAG_NO_ORPHANS env var in main()→install() instead.
    if (cmd == .RunCommand || cmd == .AutoCommand || cmd == .TestCommand) {
        if (args.flag("--no-orphans")) bun.ParentDeathWatchdog.enable();
    }

    if (cmd == .RunCommand || cmd == .AutoCommand) {
        ctx.filters = args.options("--filter");
        ctx.workspaces = args.flag("--workspaces");
        ctx.if_present = args.flag("--if-present");
        ctx.parallel = args.flag("--parallel");
        ctx.sequential = args.flag("--sequential");
        ctx.no_exit_on_error = args.flag("--no-exit-on-error");

        if (elide_lines := args.option("--elide-lines")) {
            if (elide_lines.len > 0) {
                ctx.bundler_options.elide_lines = std.fmt.parseInt(usize, elide_lines, 10) catch {
                    Output.prettyErrorln("<r><red>error<r>: Invalid elide-lines: \"{s}\"", .{elide_lines});
                    Global.exit(1);
                };
            }
        }
    }

    if (cmd == .TestCommand) {
        if (timeout_ms := args.option("--timeout")) {
            if (timeout_ms.len > 0) {
                ctx.test_options.default_timeout_ms = std.fmt.parseInt(u32, timeout_ms, 10) catch {
                    Output.prettyErrorln("<r><red>error<r>: Invalid --timeout: \"{s}\"", .{timeout_ms});
                    Output.flush();
                    Global.exit(1);
                };
            }
        }

        if (max_concurrency := args.option("--max-concurrency")) {
            if (max_concurrency.len > 0) {
                ctx.test_options.max_concurrency = std.fmt.parseInt(u32, max_concurrency, 10) catch {
                    Output.prettyErrorln("<r><red>error<r>: Invalid max-concurrency: \"{s}\"", .{max_concurrency});
                    Global.exit(1);
                };
            }
        }

        if (!ctx.test_options.coverage.enabled) {
            ctx.test_options.coverage.enabled = args.flag("--coverage");
        }

        if (args.options("--coverage-reporter").len > 0) {
            ctx.test_options.coverage.enabled = true;
            ctx.test_options.coverage.reporters = { text: false, lcov: false };
            for (reporter of args.options("--coverage-reporter")) {
                if (bun.strings.eqlComptime(reporter, "text")) {
                    ctx.test_options.coverage.reporters.text = true;
                } else if (bun.strings.eqlComptime(reporter, "lcov")) {
                    ctx.test_options.coverage.reporters.lcov = true;
                } else {
                    Output.prettyErrorln("<r><red>error<r>: invalid coverage reporter '{s}'. Available options: 'text' (console output), 'lcov' (code coverage file)", .{reporter});
                    Global.exit(1);
                }
            }
        }

        if (reporter_outfile := args.option("--reporter-outfile")) {
            ctx.test_options.reporter_outfile = reporter_outfile;
        }

        if (junit_suites_str := args.option("--reporter-junit-suites")) {
            if (suites := test_command.JunitSuites.fromName(junit_suites_str)) {
                test_command.bunfig_junit_suites = suites;
            } else {
                Output.prettyErrorln("<r><red>error<r>: --reporter-junit-suites expects 'nested' or 'flat', received \"{s}\"", .{junit_suites_str});
                Global.exit(1);
            }
        }

        if (reporter := args.option("--reporter")) {
            if (strings.eqlComptime(reporter, "junit")) {
                if (ctx.test_options.reporter_outfile == null) {
                    Output.errGeneric("--reporter=junit requires --reporter-outfile [file] to specify where to save the XML report", {});
                    Global.crash();
                }
                ctx.test_options.reporters.junit = true;
            } else if (strings.eqlComptime(reporter, "dots") || strings.eqlComptime(reporter, "dot")) {
                ctx.test_options.reporters.dots = true;
            } else {
                Output.errGeneric("unsupported reporter format '{s}'. Available options: 'junit' (for XML test results), 'dots'", .{reporter});
                Global.crash();
            }
        }

        // Handle --dots flag as shorthand for --reporter=dots
        if (args.flag("--dots")) {
            ctx.test_options.reporters.dots = true;
        }

        // Handle --only-failures flag
        if (args.flag("--only-failures")) {
            ctx.test_options.reporters.only_failures = true;
        }

        if (dir := args.option("--coverage-dir")) {
            ctx.test_options.coverage.reports_directory = dir;
        }

        if (args.options("--path-ignore-patterns").len > 0) {
            ctx.test_options.path_ignore_patterns = args.options("--path-ignore-patterns");
            ctx.test_options.path_ignore_patterns_from_cli = true;
        }

        if (bail := args.option("--bail")) {
            if (bail.len > 0) {
                ctx.test_options.bail = std.fmt.parseInt(u32, bail, 10) catch e => {
                    Output.prettyErrorln("<r><red>error<r>: --bail expects a number: {s}", .{@errorName(e)});
                    Output.flush();
                    Global.exit(1);
                };

                if (ctx.test_options.bail == 0) {
                    Output.prettyErrorln("<r><red>error<r>: --bail expects a number greater than 0", {});
                    Output.flush();
                    Global.exit(1);
                }
            } else {
                ctx.test_options.bail = 1;
            }
        }
        if (repeat_count := args.option("--rerun-each")) {
            if (repeat_count.len > 0) {
                ctx.test_options.repeat_count = std.fmt.parseInt(u32, repeat_count, 10) catch e => {
                    Output.prettyErrorln("<r><red>error<r>: --rerun-each expects a number: {s}", .{@errorName(e)});
                    Global.exit(1);
                };
            }
        }
        if (retry_count := args.option("--retry")) {
            if (retry_count.len > 0) {
                ctx.test_options.retry = std.fmt.parseInt(u32, retry_count, 10) catch e => {
                    Output.prettyErrorln("<r><red>error<r>: --retry expects a number: {s}", .{@errorName(e)});
                    Global.exit(1);
                };
            }
        }
        if (ctx.test_options.retry != 0 && ctx.test_options.repeat_count != 0) {
            Output.prettyErrorln("<r><red>error<r>: --retry cannot be used with --rerun-each", {});
            Global.exit(1);
        }
        if (namePattern := args.option("--test-name-pattern")) {
            ctx.test_options.test_filter_pattern = namePattern;
            const regex = RegularExpression.init(bun.String.fromBytes(namePattern), RegularExpression.Flags.none) catch {
                Output.prettyErrorln(
                    "<r><red>error<r>: --test-name-pattern expects a valid regular expression but received {f}",
                    .{
                        bun.fmt.QuotedFormatter{
                            text: namePattern,
                        },
                    },
                );
                Global.exit(1);
            };
            unsafe {
                ctx.test_options.test_filter_regex = @ptrCast(regex);
            }
        }
        if (since := args.option("--changed")) {
            ctx.test_options.changed = since;
        }
        if (shard := args.option("--shard")) {
            const sep_opt = bun.strings.indexOfChar(shard, '/');
            if (sep_opt == null) {
                Output.prettyErrorln("<r><red>error<r>: --shard expects <d>'<r>index/count<d>'<r>, e.g. --shard=1/3", {});
                Global.exit(1);
            }
            const sep = sep_opt.?;
            const index_str = shard[0..sep];
            const count_str = shard[sep + 1 ..];
            const index = std.fmt.parseInt(u32, index_str, 10) catch {
                Output.prettyErrorln("<r><red>error<r>: --shard index must be a positive integer, got \"{s}\"", .{index_str});
                Global.exit(1);
            };
            const count = std.fmt.parseInt(u32, count_str, 10) catch {
                Output.prettyErrorln("<r><red>error<r>: --shard count must be a positive integer, got \"{s}\"", .{count_str});
                Global.exit(1);
            };
            if (count == 0) {
                Output.prettyErrorln("<r><red>error<r>: --shard count must be greater than 0", {});
                Global.exit(1);
            }
            if (index == 0 || index > count) {
                Output.prettyErrorln("<r><red>error<r>: --shard index must be between 1 and {d}, got {d}", .{ count, index });
                Global.exit(1);
            }
            ctx.test_options.shard = { index: index, count: count };
        }
        const timings_opts = args.options("--timings");
        if (timings_opts.len > 0) {
            let list = std.array_list.Managed(string).init(allocator);
            for (p of timings_opts) {
                if (p.len == 0) {
                    Output.prettyErrorln("<r><red>error<r>: --timings expects a file path", {});
                    Global.exit(1);
                }
                let dup = false;
                for (existing of list.items) {
                    if (bun.strings.eqlLong(existing, p, true)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    list.append(p) catch bun.outOfMemory();
                }
            }
            ctx.test_options.timings_files = list.items;
        }
        ctx.test_options.update_timings = args.flag("--update-timings");
        if (ctx.test_options.update_timings && ctx.test_options.timings_files.len == 0) {
            Output.prettyErrorln("<r><red>error<r>: --update-timings requires --timings, e.g. --timings=.bun-test-timings.json --update-timings", {});
            Global.exit(1);
        }
        const files_from_opts = args.options("--files-from");
        if (files_from_opts.len > 0) {
            let list = std.array_list.Managed(string).init(allocator);
            for (p of files_from_opts) {
                if (p.len == 0) {
                    Output.prettyErrorln("<r><red>error<r>: --files-from expects a file path", {});
                    Global.exit(1);
                }
                list.append(p) catch bun.outOfMemory();
            }
            ctx.test_options.files_from = list.items;
        }
        ctx.test_options.update_snapshots = args.flag("--update-snapshots");
        ctx.test_options.run_todo = args.flag("--todo");
        ctx.test_options.only = args.flag("--only");
        ctx.test_options.pass_with_no_tests = args.flag("--pass-with-no-tests");
        ctx.test_options.concurrent = args.flag("--concurrent");
        ctx.test_options.randomize = args.flag("--randomize");
        const no_isolate = args.flag("--no-isolate");
        const isolate_opt = args.option("--isolate");
        ctx.test_options.isolate = isolate_opt != null && !no_isolate;
        if (val := isolate_opt) {
            if (val.len == 0 || strings.eqlComptime(val, "global")) {
                ctx.test_options.isolate_modules = false;
            } else if (strings.eqlComptime(val, "modules")) {
                ctx.test_options.isolate_modules = !no_isolate;
            } else {
                Output.prettyErrorln("<red>error<r>: --isolate expects \"global\" or \"modules\", received \"{s}\"", .{val});
                Global.exit(1);
            }
        }
        if (env_name := args.option("--environment")) {
            if (strings.eqlComptime(env_name, "node")) {
                ctx.test_options.environment = .node;
            } else if (strings.eqlComptime(env_name, "jsdom")) {
                ctx.test_options.environment = .jsdom;
            } else if (strings.eqlComptime(env_name, "happy-dom")) {
                ctx.test_options.environment = .happy_dom;
            } else {
                Output.prettyErrorln("<red>error<r>: --environment expects 'node', 'jsdom' or 'happy-dom', received \"{s}\"", .{env_name});
                Global.exit(1);
            }
        }
        // Vitest's --globals is a boolean, and Bun always defines the globals.
        if (globals_name := args.option("--globals")) {
            if (!strings.eqlComptime(globals_name, "") && !strings.eqlComptime(globals_name, "true") && !strings.eqlComptime(globals_name, "false")) {
                if (strings.eqlComptime(globals_name, "bun")) {
                    ctx.test_options.globals = .bun;
                } else if (strings.eqlComptime(globals_name, "vitest")) {
                    ctx.test_options.globals = .vitest;
                } else {
                    Output.prettyErrorln("<r><red>error<r>: --globals expects 'bun' or 'vitest', received \"{s}\"", .{globals_name});
                    Global.exit(1);
                }
            }
        }
        ctx.test_options.test_worker = args.flag("--test-worker");

        if (fd_str := args.option("--aot-graph-fd")) {
            const parsed_fd = std.fmt.parseInt(i32, fd_str, 10) catch {
                Output.errGeneric("Invalid --aot-graph-fd: \"{s}\"", .{fd_str});
                Global.exit(1);
            };
            ctx.test_options.aot_graph_fd = parsed_fd;
        }
        if (args.flag("--aot") || args.flag("--debug-aot")) {
            ctx.bundler_options.aot = true;
        }
        if (args.flag("--aot-allow-code-from-disk")) {
            if (!ctx.bundler_options.aot && ctx.test_options.aot_graph_fd == null) {
                Output.errGeneric("--aot-allow-code-from-disk requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.aot_allow_code_from_disk = true;
        }
        if (args.flag("--aot-refuse-code-from-disk")) {
            ctx.bundler_options.aot_refuse_code_from_disk = true;
        }
        if (args.flag("--aot-huge-heap")) {
            if (!ctx.bundler_options.aot && ctx.test_options.aot_graph_fd == null) {
                Output.errGeneric("--aot-huge-heap is only valid with bun build --compile --aot and bun compile", {});
                Global.exit(1);
            }
            ctx.bundler_options.aot_huge_heap = true;
        }
        if (args.flag("--no-compile-function-source")) {
            ctx.bundler_options.compile_function_source = false;
        }

        if (parallel_str := args.option("--parallel")) {
            const parsed: u32 = if (parallel_str.len > 0)
                std.fmt.parseInt(u32, parallel_str, 10) catch {
                    Output.prettyErrorln("<red>error<r>: --parallel expects a positive integer, received \"{s}\"", .{parallel_str});
                    Global.exit(1);
                }
            else
                @max(bun.getThreadCount(), 1);
            if (parsed == 0) {
                Output.prettyErrorln("<red>error<r>: --parallel expects a positive integer, received \"0\"", {});
                Global.exit(1);
            }
            ctx.test_options.parallel = parsed;
            ctx.test_options.isolate = !no_isolate;
        }

        if (delay_str := args.option("--parallel-delay")) {
            ctx.test_options.parallel_delay_ms = std.fmt.parseInt(u32, delay_str, 10) catch {
                Output.prettyErrorln("<red>error<r>: --parallel-delay expects a non-negative integer (milliseconds), received \"{s}\"", .{delay_str});
                Global.exit(1);
            };
        }

        if (seed_str := args.option("--seed")) {
            ctx.test_options.randomize = true;
            ctx.test_options.seed = std.fmt.parseInt(u32, seed_str, 10) catch {
                Output.prettyErrorln("<red>error<r>: Invalid seed value: {s}", .{seed_str});
                std.process.exit(1);
            };
        }
    }

    ctx.args.absolute_working_dir = cwd;
    ctx.positionals = args.positionals();

    if (comptime Command.Tag.loads_config.get(cmd)) {
        loadConfigWithCmdArgs(cmd, allocator, args, ctx)?;
    }

    let opts: Api.TransformOptions = ctx.args;

    const defines_tuple = DefineColonList.resolve(allocator, args.options("--define"))?;

    if (defines_tuple.keys.len > 0) {
        opts.define = {
            keys: defines_tuple.keys,
            values: defines_tuple.values,
        };
    }

    opts.drop = args.options("--drop");
    ctx.bundler_options.drop_labels = args.options("--drop-labels");
    opts.feature_flags = args.options("--feature");

    // Node added a `--loader` flag (that's kinda like `--register`). It's
    // completely different from ours.
    const empty_loader_keys: [0]string = undefined;
    const empty_loader_vals: [0]bun.schema.api.Loader = undefined;
    const loader_tuple = if (cmd != .RunAsNodeCommand)
        LoaderColonList.resolve(allocator, args.options("--loader"))?
    else
        LoaderColonList{ keys: empty_loader_keys[0..0], values: empty_loader_vals[0..0] };

    if (loader_tuple.keys.len > 0) {
        opts.loaders = {
            extensions: loader_tuple.keys,
            loaders: loader_tuple.values,
        };
    }

    if (ts_raw := args.option("--tsconfig-raw")) {
        if (ts_raw.len > 0) {
            if (args.option("--tsconfig-override") != null) {
                Output.errGeneric("Cannot use both --tsconfig-raw and --tsconfig-override", .{});
                Global.exit(1);
            }
            opts.tsconfig_raw = ts_raw;
        } else {
            opts.tsconfig_raw = null;
        }
    } else {
        opts.tsconfig_raw = null;
    }

    if (ts := args.option("--tsconfig-override")) {
        let ts_arr: [1]string = [ts];
        let use_loose = false;
        if (comptime !Environment.isWindows) {
            if (std.mem.indexOfScalar(u8, ts, '\\') != null) {
                if (joined_loose := resolve_path.joinAbsStringBufChecked(cwd, &tsconfig_override_buf, &ts_arr, .loose)) {
                    if (bun.sys.exists(joined_loose)) {
                        opts.tsconfig_override = joined_loose;
                        use_loose = true;
                    }
                } else {
                    const buf = allocator.alloc(u8, cwd.len + ts.len + 4) catch bun.outOfMemory();
                    const joined_loose = resolve_path.joinAbsStringBuf(cwd, buf, &ts_arr, .loose);
                    if (bun.sys.exists(joined_loose)) {
                        opts.tsconfig_override = joined_loose;
                        use_loose = true;
                    }
                }
            }
        }
        if (!use_loose) {
            if (joined := resolve_path.joinAbsStringBufChecked(cwd, &tsconfig_override_buf, &ts_arr, .auto)) {
                opts.tsconfig_override = joined;
            } else {
                const buf = allocator.alloc(u8, cwd.len + ts.len + 4) catch bun.outOfMemory();
                opts.tsconfig_override = resolve_path.joinAbsStringBuf(cwd, buf, &ts_arr, .auto);
            }
        }
    } else {
        opts.tsconfig_override = null;
    }

    opts.main_fields = args.options("--main-fields");
    // we never actually supported inject.
    // opts.inject = args.options("--inject");
    opts.env_files = args.options("--env-file");
    opts.extension_order = args.options("--extension-order");

    if (args.flag("--no-env-file") || cmd == .RunAsNodeCommand) {
        opts.disable_default_env_files = true;
    }

    if (args.flag("--preserve-symlinks")) {
        opts.preserve_symlinks = true;
    }
    if (args.flag("--preserve-symlinks-main")) {
        ctx.runtime_options.preserve_symlinks_main = true;
    }

    ctx.passthrough = args.remaining();

    if (cmd == .AutoCommand || cmd == .RunCommand || cmd == .BuildCommand || cmd == .TestCommand) {
        if (args.options("--conditions").len > 0) {
            opts.conditions = args.options("--conditions");
        }
        let has_aot_flag = args.flag("--aot");
        if (!has_aot_flag) {
            for (raw_arg of std.os.argv) {
                const a = std.mem.span(raw_arg);
                if (std.mem.eql(u8, a, "--")) break;
                if (std.mem.startsWith(u8, a, "--aot-graph-fd=") || std.mem.eql(u8, a, "--aot-checked")) {
                    has_aot_flag = true;
                    break;
                }
            }
        }
        const wants_aot_condition = has_aot_flag &&
            (cmd != .BuildCommand || args.flag("--compile"));
        if (wants_aot_condition) {
            let conds = std.array_list.Managed(string).initCapacity(ctx.allocator, opts.conditions.len + 1) catch unreachable;
            if (opts.conditions.len > 0) conds.appendSliceAssumeCapacity(opts.conditions);
            conds.appendAssumeCapacity("aot");
            opts.conditions = conds.items;
        }
    }

    // runtime commands
    if (cmd == .AutoCommand || cmd == .RunCommand || cmd == .TestCommand || cmd == .RunAsNodeCommand) {
        {
            const preloads = args.options("--preload");
            const preloads2 = args.options("--require");
            const preloads3 = args.options("--import");
            const preload4 = bun.env_var.BUN_INSPECT_PRELOAD.get();

            const total_preloads = ctx.preloads.len + preloads.len + preloads2.len + preloads3.len + (if (preload4 != null) @as(usize, 1) else @as(usize, 0));
            if (total_preloads > 0) {
                let all = std.array_list.Managed(string).initCapacity(ctx.allocator, total_preloads) catch unreachable;
                if (ctx.preloads.len > 0) all.appendSliceAssumeCapacity(ctx.preloads);
                if (preloads.len > 0) all.appendSliceAssumeCapacity(preloads);
                if (preloads2.len > 0) all.appendSliceAssumeCapacity(preloads2);
                if (preloads3.len > 0) all.appendSliceAssumeCapacity(preloads3);
                if (p := preload4) all.appendAssumeCapacity(p);
                ctx.preloads = all.items;
            }
        }

        if (args.flag("--hot")) {
            ctx.debug.hot_reload = .hot;
            if (args.flag("--no-clear-screen")) {
                bun.DotEnv.Loader.has_no_clear_screen_cli_flag = true;
            }
        } else if (args.flag("--watch")) {
            ctx.debug.hot_reload = .watch;

            // Windows applies this to the watcher child process.
            // The parent process is unable to re-launch itself
            if (!bun.Environment.isWindows)
                bun.auto_reload_on_crash = true;

            if (args.flag("--no-clear-screen")) {
                bun.DotEnv.Loader.has_no_clear_screen_cli_flag = true;
            }
            if (sig_str := args.option("--watch-kill-signal")) {
                let upper_buf: [32]u8 = undefined;
                if (sig_str.len <= upper_buf.len) {
                    let idx: usize = 0;
                    while (idx < sig_str.len) : (idx += 1) {
                        upper_buf[idx] = std.ascii.toUpper(sig_str[idx]);
                    }
                    if (sig := bun.SignalCode.Map.get(upper_buf[0..sig_str.len])) {
                        ctx.debug.watch_kill_signal = sig;
                    } else {
                        Output.prettyErrorln("TypeError [ERR_UNKNOWN_SIGNAL]: Unknown signal: {s}", .{sig_str});
                        Output.flush();
                        Global.exit(1);
                    }
                } else {
                    Output.prettyErrorln("TypeError [ERR_UNKNOWN_SIGNAL]: Unknown signal: {s}", .{sig_str});
                    Output.flush();
                    Global.exit(1);
                }
            }
        }

        if (origin := args.option("--origin")) {
            opts.origin = origin;
        }

        if (args.flag("--redis-preconnect")) {
            ctx.runtime_options.redis_preconnect = true;
        }

        if (args.flag("--sql-preconnect")) {
            ctx.runtime_options.sql_preconnect = true;
        }

        if (args.flag("--no-addons")) {
            // used for disabling process.dlopen and
            // for disabling export condition "node-addons"
            opts.allow_addons = false;
        }

        if (unhandled_rejections := args.option("--unhandled-rejections")) {
            if (ur := Api.UnhandledRejections.map.get(unhandled_rejections)) {
                opts.unhandled_rejections = ur;
            } else {
                Output.errGeneric("Invalid value for --unhandled-rejections: \"{s}\". Must be one of \"strict\", \"throw\", \"warn\", \"none\", \"warn-with-error-code\"\n", .{unhandled_rejections});
                Global.exit(1);
            }
        }

        if (port_str := args.option("--port")) {
            if (comptime cmd == .RunAsNodeCommand) {
                // TODO: prevent `node --port <script>` from working
                ctx.runtime_options.eval.script = port_str;
                ctx.runtime_options.eval.eval_and_print = true;
            } else {
                opts.port = std.fmt.parseInt(u16, port_str, 10) catch {
                    Output.errFmt(
                        bun.fmt.outOfRange(port_str, {
                            field_name: "--port",
                            min: 0,
                            max: std.math.maxInt(u16),
                        }),
                    );
                    Output.note("To evaluate TypeScript here, use 'bun --print'", {});
                    Global.exit(1);
                };
            }
        }

        if (size_str := args.option("--max-http-header-size")) {
            const size = std.fmt.parseInt(usize, size_str, 10) catch {
                Output.errGeneric("Invalid value for --max-http-header-size: \"{s}\". Must be a positive integer\n", .{size_str});
                Global.exit(1);
            };
            if (size == 0) {
                bun.http.max_http_header_size = 1024 * 1024 * 1024;
            } else {
                bun.http.max_http_header_size = size;
            }
        }

        if (timeout_str := args.option("--network-family-autoselection-attempt-timeout")) {
            const parsed = std.fmt.parseFloat(f64, timeout_str) catch null;
            if (val := parsed) {
                if (!std.math.isNan(val) && !std.math.isInf(val)) {
                    if (val > 2147483647.0) {
                        node_net_binding.autoSelectFamilyAttemptTimeoutDefault = 500;
                    } else if (val >= 1.0) {
                        const truncated = @as(u32, @intFromFloat(val));
                        node_net_binding.autoSelectFamilyAttemptTimeoutDefault = if (truncated < 10) 10 else truncated;
                    }
                }
            }
        }

        if (user_agent := args.option("--user-agent")) {
            if (std.mem.indexOfAny(u8, user_agent, "\r\n\x00") != null) {
                Output.errGeneric("Invalid value for --user-agent: must not contain a newline or NUL byte", .{});
                Global.exit(1);
            }
            bun.http.overridden_default_user_agent = user_agent;
        }

        if (args.flag("--prefer-offline")) {
            ctx.debug.offline_mode_setting = Bunfig.OfflineMode.offline;
        } else if (args.flag("--prefer-latest")) {
            ctx.debug.offline_mode_setting = Bunfig.OfflineMode.latest;
        } else if (ctx.debug.offline_mode_setting == null) {
            ctx.debug.offline_mode_setting = Bunfig.OfflineMode.online;
        }

        if (args.flag("--no-install")) {
            ctx.debug.global_cache = .disable;
        } else if (args.flag("-i")) {
            ctx.debug.global_cache = .fallback;
        } else if (enum_value := args.option("--install")) {
            // -i=auto --install=force, --install=disable
            if (result := options.GlobalCache.Map.get(enum_value)) {
                ctx.debug.global_cache = result;
                // -i, --install
            } else if (enum_value.len == 0) {
                ctx.debug.global_cache = options.GlobalCache.force;
            } else {
                Output.errGeneric("Invalid value for --install: \"{s}\". Must be either \"auto\", \"fallback\", \"force\", or \"disable\"\n", .{enum_value});
                Global.exit(1);
            }
        }

        if (script := args.option("--print")) {
            if (strings.eqlComptime(script, "e") && ctx.positionals.len > 0 && hasCombinedPrintEvalFlag("-pe")) {
                ctx.runtime_options.eval.script = ctx.positionals[0];
                ctx.positionals = ctx.positionals[1..];
            } else {
                ctx.runtime_options.eval.script = script;
            }
            ctx.runtime_options.eval.eval_and_print = true;
        } else if (script := args.option("--eval")) {
            if (strings.eqlComptime(script, "p") && ctx.positionals.len > 0 && hasCombinedPrintEvalFlag("-ep")) {
                ctx.runtime_options.eval.script = ctx.positionals[0];
                ctx.positionals = ctx.positionals[1..];
                ctx.runtime_options.eval.eval_and_print = true;
            } else {
                ctx.runtime_options.eval.script = script;
            }
        }
        ctx.runtime_options.if_present = args.flag("--if-present");
        ctx.runtime_options.smol = args.flag("--smol");
        ctx.runtime_options.preconnect = args.options("--fetch-preconnect");
        ctx.runtime_options.experimental_http2_fetch = args.flag("--experimental-http2-fetch");
        ctx.runtime_options.experimental_http3_fetch = args.flag("--experimental-http3-fetch");
        ctx.runtime_options.expose_gc = args.flag("--expose-gc");
        if (args.flag("--expose-internals")) {
            bun.jsc.ModuleLoader.is_allowed_to_use_internal_testing_apis = true;
        }
        if (args.flag("--experimental-stream-iter")) {
            HardcodedModulePkg.setStreamIterEnabled(true);
        }

        if (depth_str := args.option("--console-depth")) {
            const depth = std.fmt.parseInt(u16, depth_str, 10) catch {
                Output.errGeneric("Invalid value for --console-depth: \"{s}\". Must be a positive integer\n", .{depth_str});
                Global.exit(1);
            };
            // Treat depth=0 as maxInt(u16) for infinite depth
            ctx.runtime_options.console_depth = if (depth == 0) std.math.maxInt(u16) else depth;
        }

        if (order := args.option("--dns-result-order")) {
            ctx.runtime_options.dns_result_order = order;
        }

        const has_cron_title = args.option("--cron-title");
        const has_cron_period = args.option("--cron-period");
        if (t := has_cron_title) {
            ctx.runtime_options.cron_title = t;
        }
        if (p := has_cron_period) {
            ctx.runtime_options.cron_period = p;
        }
        if ((has_cron_title != null) != (has_cron_period != null)) {
            Output.errGeneric("--cron-title and --cron-period must be provided together", {});
            Global.exit(1);
        }
        if (has_cron_title != null && (ctx.runtime_options.cron_title.len == 0 || ctx.runtime_options.cron_period.len == 0)) {
            Output.errGeneric("--cron-title and --cron-period must not be empty", {});
            Global.exit(1);
        }

        if (codegen_val := args.option("--disallow-code-generation-from-strings")) {
            if (codegen_val.len == 0) {
                unsafe { Bun__StartupOpts__disallowCodeGenFromStrings(1); }
            } else if (strings.eqlComptime(codegen_val, "strict")) {
                unsafe { Bun__StartupOpts__disallowCodeGenFromStrings(2); }
            } else {
                Output.errGeneric("Invalid value for --disallow-code-generation-from-strings: \"{s}\". Must be \"strict\", or no value\n", .{codegen_val});
                Global.exit(1);
            }
        }
        const codegen_strict = unsafe { Bun__codeGenerationFromStrings() } == 2;
        if (codegen_strict) {
            if (args.option("--inspect") != null) {
                Output.errGeneric("--inspect cannot be used with --disallow-code-generation-from-strings=strict: the inspector evaluates code from strings", {});
                Global.exit(1);
            } else if (args.option("--inspect-wait") != null) {
                Output.errGeneric("--inspect-wait cannot be used with --disallow-code-generation-from-strings=strict: the inspector evaluates code from strings", {});
                Global.exit(1);
            } else if (args.option("--inspect-brk") != null) {
                Output.errGeneric("--inspect-brk cannot be used with --disallow-code-generation-from-strings=strict: the inspector evaluates code from strings", {});
                Global.exit(1);
            } else if (bun.getenvZ("BUN_INSPECT") != null) {
                Output.errGeneric("BUN_INSPECT cannot be used with --disallow-code-generation-from-strings=strict: the inspector evaluates code from strings", {});
                Global.exit(1);
            }
            if (bun.getenvZ("BUN_INSPECT_CONNECT_TO") != null) {
                Output.warn("BUN_INSPECT_CONNECT_TO is ignored with --disallow-code-generation-from-strings=strict: the inspector evaluates code from strings", .{});
                Output.flush();
            }
        }

        if (inspect_flag := args.option("--inspect")) {
            ctx.runtime_options.debugger = if (inspect_flag.len == 0)
                Command.Debugger{ enable: {} }
            else
                Command.Debugger{ enable: {
                    path_or_port: inspect_flag,
                } };
        } else if (inspect_flag := args.option("--inspect-wait")) {
            ctx.runtime_options.debugger = if (inspect_flag.len == 0)
                Command.Debugger{ enable: {
                    wait_for_connection: true,
                } }
            else
                Command.Debugger{ enable: {
                    path_or_port: inspect_flag,
                    wait_for_connection: true,
                } };
        } else if (inspect_flag := args.option("--inspect-brk")) {
            ctx.runtime_options.debugger = if (inspect_flag.len == 0)
                Command.Debugger{ enable: {
                    wait_for_connection: true,
                    set_breakpoint_on_first_line: true,
                } }
            else
                Command.Debugger{ enable: {
                    path_or_port: inspect_flag,
                    wait_for_connection: true,
                    set_breakpoint_on_first_line: true,
                } };
        }

        const cpu_prof_flag = args.flag("--cpu-prof");
        const cpu_prof_md_flag = args.flag("--cpu-prof-md");

        // --cpu-prof-md alone enables profiling with markdown format
        // --cpu-prof alone enables profiling with JSON format
        // Both flags together enable profiling with both formats
        if (cpu_prof_flag || cpu_prof_md_flag) {
            ctx.runtime_options.cpu_prof.enabled = true;
            if (name := args.option("--cpu-prof-name")) {
                ctx.runtime_options.cpu_prof.name = name;
            }
            if (dir := args.option("--cpu-prof-dir")) {
                ctx.runtime_options.cpu_prof.dir = dir;
            }
            // md_format is true if --cpu-prof-md is passed (regardless of --cpu-prof)
            ctx.runtime_options.cpu_prof.md_format = cpu_prof_md_flag;
            // json_format is true if --cpu-prof is passed (regardless of --cpu-prof-md)
            ctx.runtime_options.cpu_prof.json_format = cpu_prof_flag;
            if (interval_str := args.option("--cpu-prof-interval")) {
                ctx.runtime_options.cpu_prof.interval = std.fmt.parseInt(u32, interval_str, 10) catch 1000;
            }
        } else {
            // Warn if --cpu-prof-name or --cpu-prof-dir is used without a profiler flag
            if (_ := args.option("--cpu-prof-name")) {
                Output.warn("--cpu-prof-name requires --cpu-prof or --cpu-prof-md to be enabled", {});
            }
            if (_ := args.option("--cpu-prof-dir")) {
                Output.warn("--cpu-prof-dir requires --cpu-prof or --cpu-prof-md to be enabled", {});
            }
            if (_ := args.option("--cpu-prof-interval")) {
                Output.warn("--cpu-prof-interval requires --cpu-prof or --cpu-prof-md to be enabled", {});
            }
        }

        const heap_prof_v8 = args.flag("--heap-prof");
        const heap_prof_md = args.flag("--heap-prof-md");

        if (heap_prof_v8 && heap_prof_md) {
            // Both flags specified - warn and use markdown format
            Output.warn("Both --heap-prof and --heap-prof-md specified; using --heap-prof-md (markdown format)", {});
            ctx.runtime_options.heap_prof.enabled = true;
            ctx.runtime_options.heap_prof.text_format = true;
            if (name := args.option("--heap-prof-name")) {
                ctx.runtime_options.heap_prof.name = name;
            }
            if (dir := args.option("--heap-prof-dir")) {
                ctx.runtime_options.heap_prof.dir = dir;
            }
            if (interval_str := args.option("--heap-prof-interval")) {
                ctx.runtime_options.heap_prof.interval = std.fmt.parseInt(u32, interval_str, 10) catch 524288;
            }
        } else if (heap_prof_v8 || heap_prof_md) {
            ctx.runtime_options.heap_prof.enabled = true;
            ctx.runtime_options.heap_prof.text_format = heap_prof_md;
            if (name := args.option("--heap-prof-name")) {
                ctx.runtime_options.heap_prof.name = name;
            }
            if (dir := args.option("--heap-prof-dir")) {
                ctx.runtime_options.heap_prof.dir = dir;
            }
            if (interval_str := args.option("--heap-prof-interval")) {
                ctx.runtime_options.heap_prof.interval = std.fmt.parseInt(u32, interval_str, 10) catch 524288;
            }
        } else {
            const exe = if (bun.argv.len > 0) bun.argv[0] else "bun";
            if (_ := args.option("--heap-prof-name")) {
                Output.prettyErrorln("{s}: --heap-prof-name must be used with --heap-prof", .{exe});
                Output.flush();
                Global.exit(9);
            }
            if (_ := args.option("--heap-prof-dir")) {
                Output.prettyErrorln("{s}: --heap-prof-dir must be used with --heap-prof", .{exe});
                Output.flush();
                Global.exit(9);
            }
            if (interval_str := args.option("--heap-prof-interval")) {
                if (!strings.eqlComptime(interval_str, "524288")) {
                    Output.prettyErrorln("{s}: --heap-prof-interval must be used with --heap-prof", .{exe});
                    Output.flush();
                    Global.exit(9);
                }
            }
        }

        if (args.flag("--no-deprecation")) {
            Bun__Node__ProcessNoDeprecation = true;
        }
        if (args.flag("--throw-deprecation")) {
            Bun__Node__ProcessThrowDeprecation = true;
        }
        if (args.flag("--trace-deprecation")) {
            Bun__Node__ProcessTraceDeprecation = true;
        }
        if (args.flag("--trace-warnings")) {
            Bun__Node__ProcessTraceWarnings = true;
        }
        if (args.flag("--pending-deprecation")) {
            Bun__Node__ProcessPendingDeprecation = true;
        }
        if (args.flag("--no-warnings")) {
            Bun__Node__ProcessNoWarnings = true;
        }
        const disable_warning_opts = args.options("--disable-warning");
        if (disable_warning_opts.len > 0) {
            disabled_warnings.clearRetainingCapacity();
            for (entry of disable_warning_opts) {
                let it = std.mem.splitScalar(u8, entry, ',');
                while (part := it.next()) {
                    if (part.len > 0) {
                        disabled_warnings.append(bun.default_allocator, part) catch bun.outOfMemory();
                    }
                }
            }
        }
        if (title := args.option("--title")) {
            CLI.Bun__Node__ProcessTitle = title;
        }
        if (args.flag("--zero-fill-buffers")) {
            Bun__Node__ZeroFillBuffers = true;
        }
        if (args.flag("--insecure-http-parser")) {
            Bun__Node__InsecureHttpParser = true;
        }
        if (rw := args.option("--redirect-warnings")) {
            if (rw.len > 0) {
                redirect_warnings = rw;
                Bun__Node__RedirectWarnings = (bun.default_allocator.dupeZ(u8, rw) catch bun.outOfMemory()).ptr;
            }
        }
        if (comptime cmd != .TestCommand) {
            if (fd_str := args.option("--aot-graph-fd")) {
                const parsed_fd = std.fmt.parseInt(i32, fd_str, 10) catch {
                    Output.errGeneric("Invalid --aot-graph-fd: \"{s}\"", .{fd_str});
                    Global.exit(1);
                };
                ctx.test_options.aot_graph_fd = parsed_fd;
            }
            if (args.flag("--aot") || args.flag("--debug-aot")) {
                ctx.bundler_options.aot = true;
            }
            if (args.flag("--aot-allow-code-from-disk")) {
                ctx.bundler_options.aot_allow_code_from_disk = true;
            }
            if (args.flag("--aot-refuse-code-from-disk")) {
                ctx.bundler_options.aot_refuse_code_from_disk = true;
            }
            if (args.flag("--aot-huge-heap")) {
                if (!args.flag("--debug-aot") && ctx.test_options.aot_graph_fd == null) {
                    Output.errGeneric("--aot-huge-heap is only valid with bun build --compile --aot and bun compile", {});
                    Global.exit(1);
                }
                ctx.bundler_options.aot_huge_heap = true;
            }
            if (args.flag("--no-compile-function-source")) {
                ctx.bundler_options.compile_function_source = false;
            }
        }
    }

    {
        const use_system_ca = args.flag("--use-system-ca");
        const use_openssl_ca = args.flag("--use-openssl-ca");
        const use_bundled_ca = args.flag("--use-bundled-ca");

        // Disallow any combination > 1
        if (@as(u8, @intFromBool(use_system_ca)) + @as(u8, @intFromBool(use_openssl_ca)) + @as(u8, @intFromBool(use_bundled_ca)) > 1) {
            Output.prettyErrorln("<r><red>error<r>: choose exactly one of --use-system-ca, --use-openssl-ca, or --use-bundled-ca", {});
            Global.exit(1);
        }

        // CLI overrides env var (NODE_USE_SYSTEM_CA)
        if (use_bundled_ca) {
            Bun__Node__CAStore = .bundled;
            Global.setCaStoreIndex(2);
        } else if (use_openssl_ca) {
            Bun__Node__CAStore = .openssl;
            Global.setCaStoreIndex(1);
        } else if (use_system_ca) {
            Bun__Node__CAStore = .system;
            Global.setCaStoreIndex(0);
        } else {
            if (bun.env_var.NODE_USE_SYSTEM_CA.get()) {
                Bun__Node__CAStore = .system;
            }
        }

        // Back-compat boolean used by native code until fully migrated
        Bun__Node__UseSystemCA = (Bun__Node__CAStore == .system);
    }

    if (opts.port != null && opts.origin == null) {
        opts.origin = std.fmt.allocPrint(allocator, "http://localhost:{d}/", .{opts.port.?})?;
    }

    const output_dir: string? = null;
    const output_file: string? = null;

    ctx.bundler_options.ignore_dce_annotations = args.flag("--ignore-dce-annotations");

    if (cmd == .BuildCommand) {
        const is_compile_subcmd = Command.isCompileCommand();
        if (is_compile_subcmd || args.flag("--aot")) {
            rejectUnknownCompileFlags(is_compile_subcmd, unknown_long_flags.items, !is_compile_subcmd && args.flag("--no-script"));
        }
        ctx.bundler_options.transform_only = args.flag("--no-bundle");
        ctx.bundler_options.bytecode = args.flag("--bytecode");
        if (depth_str := args.option("--bytecode-depth")) {
            ctx.bundler_options.bytecode_depth = std.fmt.parseInt(u32, depth_str, 10) catch {
                Output.errGeneric("Invalid value for --bytecode-depth: \"{s}\". Must be a non-negative integer\n", .{ depth_str });
                Global.exit(1);
            };
        }
        ctx.bundler_options.optimize_bytecode = !args.flag("--no-optimize-bytecode");

        const production = args.flag("--production");

        if (args.flag("--app")) {
            if (!bun.FeatureFlags.bake()) {
                Output.errGeneric("To use the experimental \"--app\" option, upgrade to the canary build of bun via \"bun upgrade --canary\"", {});
                Global.crash();
            }

            ctx.bundler_options.bake = true;
            ctx.bundler_options.bake_debug_dump_server = bun.FeatureFlags.bake_debugging_features &&
                args.flag("--debug-dump-server-files");
            ctx.bundler_options.bake_debug_disable_minify = bun.FeatureFlags.bake_debugging_features &&
                args.flag("--debug-no-minify");
        }

        if (ctx.bundler_options.bytecode) {
            ctx.bundler_options.output_format = .cjs;
            ctx.args.target = .bun;
        }

        if (public_path := args.option("--public-path")) {
            ctx.bundler_options.public_path = public_path;
        }

        if (banner := args.option("--banner")) {
            ctx.bundler_options.banner = banner;
        }

        if (footer := args.option("--footer")) {
            ctx.bundler_options.footer = footer;
        }

        if (value := args.option("--legal-comments")) {
            if (mode := options.LegalComments.Map.get(value)) {
                ctx.bundler_options.legal_comments = mode;
            } else {
                Output.errGeneric("Invalid value for --legal-comments: \"{s}\". Must be one of {s}", .{ value, options.LegalComments.values_str });
                Global.exit(1);
            }
        }

        const minify_flag = args.flag("--minify") || production;
        ctx.bundler_options.minify_syntax = minify_flag || args.flag("--minify-syntax") || args.flag("--minify-restructure");
        ctx.bundler_options.minify_whitespace = minify_flag || args.flag("--minify-whitespace");
        ctx.bundler_options.minify_identifiers = minify_flag || args.flag("--minify-identifiers");
        ctx.bundler_options.keep_names = args.flag("--keep-names");

        ctx.bundler_options.css_chunking = args.flag("--css-chunking");
        if (args.options("--css-target").len > 0) {
            const raw = args.options("--css-target");
            let css_targets = allocator.alloc(string, raw.len)?;
            let ci: usize = 0;
            while (ci < raw.len) : (ci += 1) {
                css_targets[ci] = raw[ci];
            }
            ctx.bundler_options.css_target = css_targets;
        }
        ctx.bundler_options.deprecated_namespace_object_setters = args.flag("--deprecated-namespace-object-setters") && !args.flag("--no-deprecated-namespace-object-setters");

        ctx.bundler_options.emit_dce_annotations = args.flag("--emit-dce-annotations") ||
            !ctx.bundler_options.minify_whitespace;

        if (args.options("--external").len > 0) {
            const ext_opts = args.options("--external");
            let externals = allocator.alloc(string, ext_opts.len)?;
            let ei: usize = 0;
            while (ei < ext_opts.len) : (ei += 1) {
                externals[ei] = ext_opts[ei];
            }
            opts.external = externals;
        }

        if (args.flag("--reject-unresolved") && args.options("--allow-unresolved").len > 0) {
            Output.prettyErrorln("<r><red>error<r>: --reject-unresolved and --allow-unresolved cannot be used together", {});
            Global.crash();
        } else if (args.flag("--reject-unresolved")) {
            ctx.bundler_options.allow_unresolved = [];
        } else if (args.options("--allow-unresolved").len > 0) {
            const raw = args.options("--allow-unresolved");
            let allow = allocator.alloc(string, raw.len)?;
            let ri: usize = 0;
            while (ri < raw.len) : (ri += 1) {
                const val = raw[ri];
                // "<empty>" sentinel represents the empty-string pattern (for matching opaque specifiers)
                allow[ri] = if (strings.eqlComptime(val, "<empty>")) "" else val;
            }
            ctx.bundler_options.allow_unresolved = allow;
        }

        if (packages := args.option("--packages")) {
            if (strings.eqlComptime(packages, "bundle")) {
                opts.packages = .bundle;
            } else if (strings.eqlComptime(packages, "external")) {
                opts.packages = .external;
            } else {
                Output.prettyErrorln("<r><red>error<r>: Invalid packages setting: \"{s}\"", .{packages});
                Global.crash();
            }
        }

        if (env := args.option("--env")) {
            if (asterisk := strings.indexOfChar(env, '*')) {
                if (asterisk == 0) {
                    ctx.bundler_options.env_behavior = .load_all;
                } else {
                    ctx.bundler_options.env_behavior = .prefix;
                    ctx.bundler_options.env_prefix = env[0..asterisk];
                }
            } else if (strings.eqlComptime(env, "inline") || strings.eqlComptime(env, "1")) {
                ctx.bundler_options.env_behavior = .load_all;
            } else if (strings.eqlComptime(env, "disable") || strings.eqlComptime(env, "0")) {
                ctx.bundler_options.env_behavior = .load_all_without_inlining;
            } else {
                Output.prettyErrorln("<r><red>error<r>: Expected 'env' to be 'inline', 'disable', or a prefix with a '*' character", {});
                Global.crash();
            }
        }

        const is_compile_cmd = brk: {
            let ci: usize = 1;
            while (ci < bun.argv.len) : (ci += 1) {
                const carg = bun.asByteSlice(bun.argv[ci]);
                if (carg.len > 0 && carg[0] == '-' && !(carg.len > 1 && carg[1] == 'e')) continue;
                break :brk strings.eqlComptime(carg, "compile");
            }
            break :brk false;
        };

        const is_check_cmd = brk: {
            let ci: usize = 1;
            while (ci < bun.argv.len) : (ci += 1) {
                const carg = bun.asByteSlice(bun.argv[ci]);
                if (carg.len > 0 && carg[0] == '-' && !(carg.len > 1 && carg[1] == 'e')) continue;
                break :brk strings.eqlComptime(carg, "check");
            }
            break :brk false;
        };

        const TargetMatcher = strings.ExactSizeMatcher(8);
        if (_target := args.option("--target")) brk: {
            if (comptime cmd == .BuildCommand) {
                if (args.flag("--compile") || is_compile_cmd) {
                    if (_target.len > 4 && strings.hasPrefixComptime(_target, "bun-")) {
                        ctx.bundler_options.compile_target = CLI.Cli.CompileTarget.@"from"(_target[3..]);
                        if (!ctx.bundler_options.compile_target.isSupported()) {
                            Output.errGeneric("Unsupported compile target: {f}\n", .{ctx.bundler_options.compile_target});
                            Global.exit(1);
                        }
                        opts.target = .bun;
                        break :brk;
                    }
                }
            }

            if (opts.target == null) {
                const matched_target = TargetMatcher.match(_target);
                if (matched_target == TargetMatcher.case("browser")) {
                    opts.target = Api.Target.browser;
                } else if (matched_target == TargetMatcher.case("node")) {
                    opts.target = Api.Target.node;
                } else if (matched_target == TargetMatcher.case("macro")) {
                    opts.target = if (cmd == .BuildCommand) Api.Target.bun_macro else Api.Target.bun;
                } else if (matched_target == TargetMatcher.case("bun")) {
                    opts.target = Api.Target.bun;
                } else {
                    opts.target = CLI.invalidTarget(&diag, _target);
                }
            }

            if (opts.target.? == .bun) {
                ctx.debug.run_in_bun = opts.target.? == .bun;
            } else {
                if (ctx.bundler_options.bytecode) {
                    Output.errGeneric("target must be 'bun' when bytecode is true. Received: {s}", .{@tagName(opts.target.?)});
                    Global.exit(1);
                }

                if (ctx.bundler_options.bake) {
                    Output.errGeneric("target must be 'bun' when using --app. Received: {s}", .{@tagName(opts.target.?)});
                }
            }
        }

        if (args.flag("--watch")) {
            ctx.debug.hot_reload = .watch;
            bun.auto_reload_on_crash = true;

            if (args.flag("--no-clear-screen")) {
                bun.DotEnv.Loader.has_no_clear_screen_cli_flag = true;
            }
        }

        ctx.bundler_options.is_compile_command = is_compile_cmd;

        const has_aot_flag = args.flag("--aot");
        const has_no_aot_flag = args.flag("--no-aot");
        const has_compile_flag = args.flag("--compile");

        if (has_aot_flag && has_no_aot_flag) {
            Output.errGeneric("Cannot use both --aot and --no-aot", {});
            Global.exit(1);
        }

        if (has_compile_flag || is_compile_cmd || (is_check_cmd && has_aot_flag)) {
            ctx.bundler_options.compile = true;
            ctx.bundler_options.inline_entrypoint_import_meta_main = true;
        }

        if (is_check_cmd && has_aot_flag) {
            ctx.bundler_options.aot = true;
            ctx.bundler_options.compile_autoload_bunfig = false;
            ctx.bundler_options.aot_testing = "NoExecutable";
        } else if (is_compile_cmd) {
            ctx.bundler_options.aot = !has_no_aot_flag;
        } else if (has_aot_flag) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--aot requires --compile", {});
                Global.exit(1);
            }
            ctx.bundler_options.aot = true;
        }
        ctx.bundler_options.no_aot = has_no_aot_flag;

        if (ctx.bundler_options.aot) {
            const default_target = CLI.Cli.CompileTarget{};
            const ct = ctx.bundler_options.compile_target;
            const is_cross_compile = ct.os != default_target.os ||
                ct.arch != default_target.arch ||
                ct.libc != default_target.libc ||
                !ct.version.eql(default_target.version);
            if (is_cross_compile) {
                if (is_compile_cmd) {
                    Output.errGeneric("bun compile can't cross-compile. It only builds for the platform it runs on\nnote: run this on the target platform, or pass --no-aot to bundle your code with the Bun runtime instead, like bun build --compile", {});
                } else {
                    Output.errGeneric("--aot can't cross-compile. It only builds for the platform it runs on", {});
                }
                Global.exit(1);
            }
            ctx.bundler_options.compile_target.baseline = default_target.baseline;
            if (aotTextHasCode(ctx.bundler_options.banner)) {
                Output.errGeneric("--aot does not support --banner with code", {});
                Global.exit(1);
            }
            if (aotTextHasCode(ctx.bundler_options.footer)) {
                Output.errGeneric("--aot does not support --footer with code", {});
                Global.exit(1);
            }
        }

        const has_development = args.flag("--development");
        const has_production = args.flag("--production");
        if (has_development && has_production) {
            Output.errGeneric("--development cannot be used with --production", {});
            Global.exit(1);
        }
        if (has_development && args.flag("--app")) {
            Output.errGeneric("--development cannot be used with --app", {});
            Global.exit(1);
        }
        ctx.bundler_options.development = has_development;

        if (args.flag("--trim")) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--trim requires --compile", {});
                Global.exit(1);
            }
            ctx.bundler_options.trim = true;
        }
        if (tl := args.option("--trim-locales")) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--trim-locales requires --compile", {});
                Global.exit(1);
            }
            ctx.bundler_options.trim = true;
            ctx.bundler_options.trim_locales = tl;
        }

        if (ss_path := args.option("--aot-stored-strings") ?? args.option("--aot-stored-strings-json")) {
            const is_json = args.option("--aot-stored-strings-json") != null;
            const form: aot_engine.StoredStringsForm = if (is_json) .JsonLines else .ZeroTerminated;
            const file_bytes = std.fs.cwd().readFileAlloc(ctx.allocator, ss_path, std.math.maxInt(usize)) catch |e| {
                Output.errGeneric("Failed to read '{s}': {s}", .{ ss_path, @errorName(e) });
                Global.exit(1);
            };
            defer ctx.allocator.free(file_bytes);
            let stored = aot_engine.readStoredStrings(ctx.allocator, file_bytes, form);
            defer stored.strings.deinit();
            defer stored.report.deinit();
            if (stored.strings.items.len > 0) {
                Output.writer().writeAll(stored.strings.items) catch {};
                Output.flush();
            }
            if (stored.report.items.len > 0) {
                Output.errorWriter().writeAll(stored.report.items) catch {};
                Output.flush();
            }
            Global.exit(@as(u8, @intCast(if (stored.verdict < 0) 2 else if (stored.verdict > 255) 1 else stored.verdict)));
        }

        if (args.flag("--aot-huge-heap")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--aot-huge-heap requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.aot_huge_heap = true;
        }
        if (args.flag("--aot-erase-types")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--aot-erase-types requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.aot_erase_types = true;
        }
        if (args.flag("--compile-in-place")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--compile-in-place requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.compile_in_place = true;
        }
        if (args.flag("--no-compile-function-source")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--no-compile-function-source requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.compile_function_source = false;
        }
        if (args.flag("--no-compile-runtime")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--no-compile-runtime requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.compile_runtime = false;
        }
        if (args.flag("--compile-inspector")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--compile-inspector requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.compile_inspector = true;
        }
        if (args.flag("--obfuscate")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--obfuscate requires --aot", {});
                Global.exit(1);
            }
            ctx.bundler_options.obfuscate = true;
        }

        if (ev := args.option("--explain")) {
            if (!ctx.bundler_options.aot) {
                Output.errGeneric("--explain requires --aot", {});
                Global.exit(1);
            }
            let mask: u16 = 0;
            let last_val: []const u8 = "text";
            let seen_any = false;
            for (raw_arg of bun.argv) {
                const arg: []const u8 = raw_arg;
                if (strings.eqlComptime(arg, "--")) break;
                let has_item = false;
                let val: []const u8 = "";
                if (strings.eqlComptime(arg, "--explain")) {
                    has_item = true;
                } else if (strings.hasPrefixComptime(arg, "--explain=")) {
                    has_item = true;
                    val = arg["--explain=".len..];
                }
                if (has_item) {
                    seen_any = true;
                    const bit: u16 = if (val.len == 0 || strings.eqlComptime(val, "text"))
                        @as(u16, 1) << 0
                    else if (strings.eqlComptime(val, "json"))
                        @as(u16, 1) << 1
                    else if (strings.eqlComptime(val, "guards"))
                        @as(u16, 1) << 2
                    else if (strings.eqlComptime(val, "guards-json"))
                        @as(u16, 1) << 3
                    else if (strings.eqlComptime(val, "trim"))
                        @as(u16, 1) << 4
                    else if (strings.eqlComptime(val, "allocations"))
                        @as(u16, 1) << 5
                    else if (strings.eqlComptime(val, "forms"))
                        @as(u16, 1) << 6
                    else if (strings.eqlComptime(val, "statistics"))
                        @as(u16, 1) << 7
                    else {
                        Output.errGeneric(
                            "Invalid value for --explain: \"{s}\". Must be one of text, json, guards, guards-json, trim, allocations, forms, statistics",
                            .{val},
                        );
                        Global.exit(1);
                    };
                    mask |= bit;
                    last_val = if (val.len > 0) val else "text";
                }
            }
            if (!seen_any) {
                const bit: u16 = if (ev.len == 0 || strings.eqlComptime(ev, "text"))
                    @as(u16, 1) << 0
                else if (strings.eqlComptime(ev, "json"))
                    @as(u16, 1) << 1
                else if (strings.eqlComptime(ev, "guards"))
                    @as(u16, 1) << 2
                else if (strings.eqlComptime(ev, "guards-json"))
                    @as(u16, 1) << 3
                else if (strings.eqlComptime(ev, "trim"))
                    @as(u16, 1) << 4
                else if (strings.eqlComptime(ev, "allocations"))
                    @as(u16, 1) << 5
                else if (strings.eqlComptime(ev, "forms"))
                    @as(u16, 1) << 6
                else if (strings.eqlComptime(ev, "statistics"))
                    @as(u16, 1) << 7
                else {
                    Output.errGeneric(
                        "Invalid value for --explain: \"{s}\". Must be one of text, json, guards, guards-json, trim, allocations, forms, statistics",
                        .{ev},
                    );
                    Global.exit(1);
                };
                mask |= bit;
                last_val = if (ev.len > 0) ev else "text";
            }
            ctx.bundler_options.explain_mask = mask;
            ctx.bundler_options.explain = last_val;
        }

        if (!ctx.bundler_options.compile_runtime) {
            if (ctx.bundler_options.trim_locales != null) {
                Output.errGeneric("Cannot use --trim-locales with --no-compile-runtime, which writes no executable", {});
                Global.exit(1);
            }
            if (ctx.bundler_options.trim) {
                Output.errGeneric("Cannot use --trim with --no-compile-runtime, which writes no executable", {});
                Global.exit(1);
            }
            if (args.option("--compile-executable-path") != null) {
                Output.errGeneric("Cannot use --compile-executable-path with --no-compile-runtime, which writes no executable", {});
                Global.exit(1);
            }
            if (args.flag("--aot-symbols")) {
                Output.errGeneric("Cannot use --aot-symbols with --no-compile-runtime, which writes no executable", {});
                Global.exit(1);
            }
        }

        if (aot_testing := args.option("--aot-testing")) {
            ctx.bundler_options.aot_testing = aot_testing;
        }
        if (aot_check := args.option("--aot-check")) {
            ctx.bundler_options.aot_check = aot_check;
        }
        if (aot_out := args.option("--aot-out")) {
            ctx.bundler_options.aot_out = aot_out;
        }
        if (aot_cpu := args.option("--aot-cpu")) {
            ctx.bundler_options.aot_cpu = aot_cpu;
        }
        if (aot_order := args.option("--aot-order")) {
            ctx.bundler_options.aot_order = aot_order;
        }
        if (aot_refs := args.option("--aot-references")) {
            if (!strings.eqlComptime(aot_refs, "narrow") && !strings.eqlComptime(aot_refs, "wide")) {
                Output.errGeneric("Invalid value for --aot-references: \"{s}\". Must be one of narrow, wide", .{aot_refs});
                Global.exit(1);
            }
            ctx.bundler_options.aot_references = aot_refs;
        }
        if (aot_threads_str := args.option("--aot-threads") ?? args.option("--threads")) {
            const parsed = std.fmt.parseInt(u32, aot_threads_str, 10) catch 0;
            if (parsed == 0) {
                Output.errGeneric("Invalid value for --aot-threads: \"{s}\". Must be a whole number above zero", .{aot_threads_str});
                Global.exit(1);
            }
            ctx.bundler_options.aot_threads = parsed;
        }
        if (project_path := args.option("--project")) {
            if (opts.tsconfig_override == null) {
                opts.tsconfig_override = project_path;
            }
        }
        if (aot_harden := args.option("--aot-harden")) {
            ctx.bundler_options.aot_harden = aot_harden;
        }
        ctx.bundler_options.aot_record_order = args.flag("--aot-record-order");
        ctx.bundler_options.aot_symbols = args.flag("--aot-symbols");
        ctx.bundler_options.aot_allow_code_from_disk = args.flag("--aot-allow-code-from-disk");
        ctx.bundler_options.aot_refuse_code_from_disk = args.flag("--aot-refuse-code-from-disk");
        if (args.flag("--no-builtin-modules")) {
            ctx.bundler_options.builtin_modules = false;
        }

        if (compile_exec_argv := args.option("--compile-exec-argv")) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--compile-exec-argv requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.compile_exec_argv = compile_exec_argv;
        }

        const bytecode_order_opts = args.options("--bytecode-order");
        if (bytecode_order_opts.len > 0) {
            if (!ctx.bundler_options.aot && (!ctx.bundler_options.compile || !ctx.bundler_options.bytecode)) {
                Output.errGeneric("--bytecode-order requires --compile --bytecode", {});
                Global.crash();
            }
            ctx.bundler_options.bytecode_order = bytecode_order_opts;
        }

        // Handle --compile-autoload-dotenv flags
        {
            const has_positive = args.flag("--compile-autoload-dotenv");
            const has_negative = args.flag("--no-compile-autoload-dotenv");

            if (has_positive || has_negative) {
                if (!ctx.bundler_options.compile) {
                    Output.errGeneric("--compile-autoload-dotenv requires --compile", {});
                    Global.crash();
                }
                if (has_positive && has_negative) {
                    Output.errGeneric("Cannot use both --compile-autoload-dotenv and --no-compile-autoload-dotenv", {});
                    Global.crash();
                }
                ctx.bundler_options.compile_autoload_dotenv = has_positive;
            }
        }

        // Handle --compile-autoload-bunfig flags
        {
            const has_positive = args.flag("--compile-autoload-bunfig");
            const has_negative = args.flag("--no-compile-autoload-bunfig");

            if (has_positive || has_negative) {
                if (!ctx.bundler_options.compile) {
                    Output.errGeneric("--compile-autoload-bunfig requires --compile", {});
                    Global.crash();
                }
                if (has_positive && has_negative) {
                    Output.errGeneric("Cannot use both --compile-autoload-bunfig and --no-compile-autoload-bunfig", {});
                    Global.crash();
                }
                ctx.bundler_options.compile_autoload_bunfig = has_positive;
            }
        }

        // Handle --compile-autoload-tsconfig flags (default: false, tsconfig not loaded at runtime)
        {
            const has_positive = args.flag("--compile-autoload-tsconfig");
            const has_negative = args.flag("--no-compile-autoload-tsconfig");

            if (has_positive || has_negative) {
                if (!ctx.bundler_options.compile) {
                    Output.errGeneric("--compile-autoload-tsconfig requires --compile", {});
                    Global.crash();
                }
                if (has_positive && has_negative) {
                    Output.errGeneric("Cannot use both --compile-autoload-tsconfig and --no-compile-autoload-tsconfig", {});
                    Global.crash();
                }
                ctx.bundler_options.compile_autoload_tsconfig = has_positive;
            }
        }

        // Handle --compile-autoload-package-json flags (default: false, package.json not loaded at runtime)
        {
            const has_positive = args.flag("--compile-autoload-package-json");
            const has_negative = args.flag("--no-compile-autoload-package-json");

            if (has_positive || has_negative) {
                if (!ctx.bundler_options.compile) {
                    Output.errGeneric("--compile-autoload-package-json requires --compile", {});
                    Global.crash();
                }
                if (has_positive && has_negative) {
                    Output.errGeneric("Cannot use both --compile-autoload-package-json and --no-compile-autoload-package-json", {});
                    Global.crash();
                }
                ctx.bundler_options.compile_autoload_package_json = has_positive;
            }
        }

        if (path := args.option("--compile-executable-path")) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--compile-executable-path requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.compile_executable_path = path;
        }
        if (jit_policy := args.option("--compile-jit-policy")) {
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--compile-jit-policy requires --compile", {});
                Global.crash();
            }
            const scale = std.fmt.parseFloat(f32, jit_policy) catch {
                Output.errorWriter().print("error: Invalid value for --compile-jit-policy: \"{s}\". Must be a number >= 1\n", .{jit_policy}) catch {};
                Output.flush();
                Global.exit(1);
            };
            if (!std.math.isFinite(scale) || scale < 1.0) {
                Output.errorWriter().print("error: Invalid value for --compile-jit-policy: \"{s}\". Must be a number >= 1\n", .{jit_policy}) catch {};
                Output.flush();
                Global.exit(1);
            }
            ctx.bundler_options.compile_jit_policy = scale;
        }

        {
            const assets = args.options("--asset");
            if (assets.len > 0) {
                if (!ctx.bundler_options.compile) {
                    Output.errGeneric("--asset requires --compile", {});
                    Global.crash();
                }
                ctx.bundler_options.compile_assets = assets;
            }
        }

        if (args.flag("--windows-hide-console")) {
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-hide-console requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-hide-console requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.hide_console = true;
        }
        if (path := args.option("--windows-icon")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-icon is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-icon requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-icon requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.icon = path;
        }
        if (title := args.option("--windows-title")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-title is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-title requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-title requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.title = title;
        }
        if (publisher := args.option("--windows-publisher")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-publisher is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-publisher requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-publisher requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.publisher = publisher;
        }
        if (version := args.option("--windows-version")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-version is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-version requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-version requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.version = version;
        }
        if (description := args.option("--windows-description")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-description is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-description requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-description requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.description = description;
        }
        if (copyright := args.option("--windows-copyright")) {
            if (!Environment.isWindows) {
                Output.errGeneric("Using --windows-copyright is only available when compiling on Windows", {});
                Global.crash();
            }
            if (ctx.bundler_options.compile_target.os != .windows) {
                Output.errGeneric("--windows-copyright requires a Windows compile target", {});
                Global.crash();
            }
            if (!ctx.bundler_options.compile) {
                Output.errGeneric("--windows-copyright requires --compile", {});
                Global.crash();
            }
            ctx.bundler_options.windows.copyright = copyright;
        }

        if (outdir := args.option("--outdir")) {
            if (outdir.len > 0) {
                ctx.bundler_options.outdir = outdir;
            }
        } else if (outfile := args.option("--outfile")) {
            if (outfile.len > 0) {
                ctx.bundler_options.outfile = outfile;
            }
        }

        if (metafile := args.option("--metafile")) {
            // If --metafile is passed without a value, default to "meta.json"
            ctx.bundler_options.metafile = if (metafile.len > 0)
                bun.handleOom(allocator.dupeZ(u8, metafile))
            else
                "meta.json";
        }

        if (metafile_md := args.option("--metafile-md")) {
            // If --metafile-md is passed without a value, default to "meta.md"
            ctx.bundler_options.metafile_md = if (metafile_md.len > 0)
                bun.handleOom(allocator.dupeZ(u8, metafile_md))
            else
                "meta.md";
        }

        if (abs_paths_str := args.option("--abs-paths")) {
            let it = std.mem.splitScalar(u8, abs_paths_str, ',');
            while (raw_item := it.next()) {
                const item = std.mem.trim(u8, raw_item, " \t");
                if (item.len == 0) continue;
                if (bun.strings.eqlComptime(item, "code")) {
                    ctx.bundler_options.abs_paths_code = true;
                } else if (bun.strings.eqlComptime(item, "metafile")) {
                    ctx.bundler_options.abs_paths_metafile = true;
                } else if (bun.strings.eqlComptime(item, "log")) {
                } else {
                    Output.errGeneric("--abs-paths: {f} is not a valid value (expected \"code\", \"log\", \"metafile\")", .{bun.fmt.quote(item)});
                    Global.exit(1);
                }
            }
        }

        if (root_dir := args.option("--root")) {
            if (root_dir.len > 0) {
                ctx.bundler_options.root_dir = root_dir;
            }
        }

        if (format_str := args.option("--format")) {
            const format_opt = options.Format.fromString(format_str);
            if (format_opt == null) {
                Output.errGeneric("--format: {f} is not a valid format (expected 'esm', 'cjs', or 'iife')", .{bun.fmt.quote(format_str)});
                Global.exit(1);
            }
            const format = format_opt.?;

            switch (format) {
                .internal_bake_dev => {
                    bun.Output.warn("--format={s} is for debugging only, and may experience breaking changes at any moment", .{format_str});
                    bun.Output.flush();
                },
                .cjs => {
                    if (ctx.args.target == null) {
                        ctx.args.target = .node;
                    }
                },
                else => {},
            }

            ctx.bundler_options.output_format = format;
            if (ctx.bundler_options.bytecode) {
                if (format != .cjs && format != .esm) {
                    Output.errGeneric("format must be 'cjs' or 'esm' when bytecode is true.", {});
                    Global.exit(1);
                }
                // ESM bytecode requires --compile because module_info (import/export metadata)
                // is only available in compiled binaries. Without it, JSC must parse the file
                // twice (once for module analysis, once for bytecode), which is a deopt.
                if (format == .esm && !ctx.bundler_options.compile) {
                    Output.errGeneric("ESM bytecode requires --compile. Use --format=cjs for bytecode without --compile.", {});
                    Global.exit(1);
                }
            }
        }

        if (args.flag("--splitting")) {
            ctx.bundler_options.code_splitting = true;
        }

        if (entry_naming := args.option("--entry-naming")) {
            if (u := options.findUnterminatedPlaceholder(entry_naming)) {
                bun.Output.errGeneric("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "--entry-naming", u.tail, u.pos });
                Global.exit(1);
            }
            ctx.bundler_options.entry_naming = strings.concat(allocator, &.{ "./", bun.strings.removeLeadingDotSlash(entry_naming) })?;
        }

        if (chunk_naming := args.option("--chunk-naming")) {
            if (u := options.findUnterminatedPlaceholder(chunk_naming)) {
                bun.Output.errGeneric("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "--chunk-naming", u.tail, u.pos });
                Global.exit(1);
            }
            ctx.bundler_options.chunk_naming = strings.concat(allocator, &.{ "./", bun.strings.removeLeadingDotSlash(chunk_naming) })?;
        }

        if (asset_naming := args.option("--asset-naming")) {
            if (u := options.findUnterminatedPlaceholder(asset_naming)) {
                bun.Output.errGeneric("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "--asset-naming", u.tail, u.pos });
                Global.exit(1);
            }
            ctx.bundler_options.asset_naming = strings.concat(allocator, &.{ "./", bun.strings.removeLeadingDotSlash(asset_naming) })?;
        }

        if (args.flag("--server-components")) {
            ctx.bundler_options.server_components = true;
            if (opts.target != null) {
                const target_val = opts.target.?;
                if (!bun.options.Target.@"from"(target_val).isServerSide()) {
                    bun.Output.errGeneric("Cannot use client-side --target={s} with --server-components", .{@tagName(opts.target.?)});
                    Global.crash();
                } else {
                    opts.target = .bun;
                }
            }
        }

        if (args.flag("--react-fast-refresh")) {
            ctx.bundler_options.react_fast_refresh = true;
        }

        if (setting := args.option("--sourcemap")) {
            if (setting.len == 0) {
                // In the future, Bun is going to make this default to .linked
                opts.source_map = .linked;
            } else if (strings.eqlComptime(setting, "inline")) {
                opts.source_map = .@"inline";
            } else if (strings.eqlComptime(setting, "none")) {
                opts.source_map = .none;
            } else if (strings.eqlComptime(setting, "external")) {
                opts.source_map = .external;
            } else if (strings.eqlComptime(setting, "linked")) {
                opts.source_map = .linked;
            } else {
                Output.prettyErrorln("<r><red>error<r>: Invalid sourcemap setting: \"{s}\"", .{setting});
                Global.crash();
            }

            // when using --compile, only `external` works, as we do not
            // look at the source map comment. so after we validate the
            // user's choice was in the list, we secretly override it
            if (ctx.bundler_options.compile && opts.target != .browser) {
                opts.source_map = .external;
            }
        }
    }

    if (opts.entry_points.len == 0) {
        let entry_points = ctx.positionals;

        switch (comptime cmd) {
            .BuildCommand => {
                const before_cmd = script_or_command.countBeforeCommand(entry_points);
                if (before_cmd < entry_points.len) {
                    entry_points = entry_points[before_cmd..];
                }
                if (entry_points.len > 0 && (strings.eqlComptime(
                    entry_points[0],
                    "build",
                ) || strings.eqlComptime(entry_points[0], "bun") || strings.eqlComptime(entry_points[0], "compile") || strings.eqlComptime(entry_points[0], "check"))) {
                    let out_entry = entry_points[1..];
                    let epi: usize = 0;
                    while (epi < entry_points.len) : (epi += 1) {
                        if (entry_points[epi].len > 0) {
                            out_entry = out_entry[epi..];
                            break;
                        }
                    }
                    entry_points = out_entry;
                }
            },
            .RunCommand => {
                if (entry_points.len > 0 && (strings.eqlComptime(
                    entry_points[0],
                    "run",
                ) || strings.eqlComptime(
                    entry_points[0],
                    "r",
                ))) {
                    entry_points = entry_points[1..];
                }
            },
            else => {},
        }

        opts.entry_points = entry_points;
    }

    const jsx_factory = args.option("--jsx-factory");
    const jsx_fragment = args.option("--jsx-fragment");
    const jsx_import_source = args.option("--jsx-import-source");
    const jsx_runtime = args.option("--jsx-runtime");
    const jsx_side_effects = args.flag("--jsx-side-effects");

    if (cmd == .AutoCommand || cmd == .RunCommand) {
        // "run.silent" in bunfig.toml
        if (args.flag("--silent")) {
            ctx.debug.silent = true;
        }

        if (elide_lines := args.option("--elide-lines")) {
            if (elide_lines.len > 0) {
                ctx.bundler_options.elide_lines = std.fmt.parseInt(usize, elide_lines, 10) catch {
                    Output.prettyErrorln("<r><red>error<r>: Invalid elide-lines: \"{s}\"", .{elide_lines});
                    Global.exit(1);
                };
            }
        }
    }

    if (cmd == .RunCommand || cmd == .AutoCommand || cmd == .BunxCommand) {
        // "run.bun" in bunfig.toml
        if (args.flag("--bun")) {
            ctx.debug.run_in_bun = true;
        }
    }

    opts.resolve = Api.ResolveMode.lazy;

    if (jsx_factory != null ||
        jsx_fragment != null ||
        jsx_import_source != null ||
        jsx_runtime != null)
    {
        let default_factory = "".*;
        let default_fragment = "".*;
        let default_import_source = "".*;
        if (opts.jsx == null) {
            let resolved_runtime = Api.JsxRuntime._none;
            if (runtime := jsx_runtime) {
                resolved_runtime = resolve_jsx_runtime(runtime)?;
            }
            opts.jsx = Api.Jsx{
                factory: (jsx_factory ?? &default_factory),
                fragment: (jsx_fragment ?? &default_fragment),
                import_source: (jsx_import_source ?? &default_import_source),
                runtime: resolved_runtime,
                development: false,
                development_origin: .default,
                side_effects: jsx_side_effects,
            };
        } else {
            let resolved_runtime = opts.jsx.?.runtime;
            if (runtime := jsx_runtime) {
                resolved_runtime = resolve_jsx_runtime(runtime)?;
            }
            opts.jsx = Api.Jsx{
                factory: (jsx_factory ?? opts.jsx.?.factory),
                fragment: (jsx_fragment ?? opts.jsx.?.fragment),
                import_source: (jsx_import_source ?? opts.jsx.?.import_source),
                runtime: resolved_runtime,
                development: opts.jsx.?.development,
                development_origin: opts.jsx.?.development_origin,
                side_effects: jsx_side_effects,
            };
        }
    }

    if (cmd == .BuildCommand) {
        if (opts.entry_points.len == 0 && !ctx.bundler_options.bake) {
            Output.prettyln("<r><b>bun build <r><d>v" ++ Global.package_json_version_with_sha ++ "<r>", {});
            Output.pretty("<r><red>error: Missing entrypoints. What would you like to bundle?<r>\n\n", {});
            Output.flush();
            Output.pretty("Usage:\n  <d>$<r> <b><green>bun build<r> \\<entrypoint\\> [...\\<entrypoints\\>] <cyan>[...flags]<r>  \n", {});
            Output.pretty("\nTo see full documentation:\n  <d>$<r> <b><green>bun build<r> --help\n", {});
            Output.flush();
            Global.exit(1);
        }

        if (args.flag("--production")) {
            let any_html = false;
            for (entry_point of opts.entry_points) {
                if (strings.hasSuffixComptime(entry_point, ".html")) {
                    any_html = true;
                    break;
                }
            }
            if (any_html) {
                ctx.bundler_options.css_chunking = true;
            }

            ctx.bundler_options.production = true;
        }
    }

    if (log_level := opts.log_level) {
        logger.Log.default_log_level = switch (log_level) {
            .debug => logger.Log.Level.debug,
            .err => logger.Log.Level.err,
            .warn => logger.Log.Level.warn,
            else => logger.Log.Level.err,
        };
        ctx.log.level = logger.Log.default_log_level;
    }

    if (args.flag("--no-macros")) {
        ctx.debug.macros = { disable: undefined };
    }

    opts.output_dir = output_dir;
    if (output_file != null)
        ctx.debug.output_file = output_file.?;

    if (cmd == .RunCommand || cmd == .AutoCommand) {
        if (shell := args.option("--shell")) {
            if (strings.eqlComptime(shell, "bun")) {
                ctx.debug.use_system_shell = false;
            } else if (strings.eqlComptime(shell, "system")) {
                ctx.debug.use_system_shell = true;
            } else {
                Output.errGeneric("Expected --shell to be one of 'bun' or 'system'. Received: \"{s}\"", .{shell});
                Global.exit(1);
            }
        }
    }

    if (Environment.show_crash_trace) {
        debug_flags.resolve_breakpoints = args.options("--breakpoint-resolve");
        debug_flags.print_breakpoints = args.options("--breakpoint-print");
    }

    return opts;
}

export let Bun__Node__ZeroFillBuffers = false;
export let Bun__Node__ProcessNoDeprecation = false;
export let Bun__Node__ProcessThrowDeprecation = false;
export let Bun__Node__ProcessTraceDeprecation = false;
export let Bun__Node__ProcessTraceWarnings = false;
export let Bun__Node__ProcessPendingDeprecation = false;
export let Bun__Node__ProcessNoWarnings = false;
export let Bun__Node__InsecureHttpParser = false;
export let Bun__Node__RedirectWarnings: ([*:0]const u8)? = null;

pub let redirect_warnings: ([]const u8)? = null;
pub let disabled_warnings: std.ArrayListUnmanaged([]const u8) = .empty;

@export pub fn Bun__Node__isWarningDisabled(name_ptr: [*]const u8, name_len: usize, code_ptr: [*]const u8, code_len: usize): bool {
    if (disabled_warnings.items.len == 0) return false;
    const name = if (name_len > 0) unsafe { name_ptr[0..name_len] } else "";
    const code = if (code_len > 0) unsafe { code_ptr[0..code_len] } else "";
    for (item of disabled_warnings.items) {
        if (name.len > 0 && strings.eql(item, name)) return true;
        if (code.len > 0 && strings.eql(item, code)) return true;
    }
    return false;
}

pub enum BunCAStore: u8 { bundled, openssl, system }
pub export let Bun__Node__CAStore: BunCAStore = .bundled;
pub export let Bun__Node__UseSystemCA = false;

type string = []const u8;

import builtin from "builtin";

import bun from "bun";
import HardcodedModulePkg from "../resolve_builtins/HardcodedModule.zig";
import node_net_binding from "../runtime/node/node_net_binding.zig";
import test_command from "./test_command.zig";
import aot_engine from "../aot/engine/shared.cp";
import script_or_command from "./script_or_command.cp";
const Bunfig = bun.Bunfig;
const Environment = bun.Environment;
const FeatureFlags = bun.FeatureFlags;
const Global = bun.Global;
const OOM = bun.OOM;
const Output = bun.Output;
const clap = bun.clap;
const js_ast = bun.ast;
const logger = bun.logger;
const options = bun.options;
const resolve_path = bun.path;
const strings = bun.strings;
const Api = bun.schema.api;
const RegularExpression = bun.jsc.RegularExpression;

const CLI = bun.cli;
const Command = CLI.Command;
const DefineColonList = CLI.DefineColonList;
const LoaderColonList = CLI.LoaderColonList;
const debug_flags = CLI.debug_flags;
fn hasCombinedPrintEvalFlag(flag: []const u8): bool {
    for (arg of bun.argv[@min(1, bun.argv.len)..]) {
        if (strings.eqlComptime(arg, "--")) break;
        if (strings.eql(arg, flag)) return true;
    }
    return false;
}

fn aotSkipLine(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == '\n' || b == '\r') return text[i + 1..];
        if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            return text[i + 3..];
        }
    }
    return "";
}

fn aotTextHasCode(text: []const u8): bool {
    let rest = if (std.mem.startsWith(u8, text, "#!")) aotSkipLine(text) else text;
    while (true) {
        let trim_idx: usize = 0;
        while (trim_idx < rest.len && (rest[trim_idx] == ' ' || rest[trim_idx] == '\t' || rest[trim_idx] == '\n' || rest[trim_idx] == '\r' || rest[trim_idx] == 0x0C)) : (trim_idx += 1) {}
        rest = rest[trim_idx..];
        if (std.mem.startsWith(u8, rest, "\xEF\xBB\xBF")) {
            rest = rest[3..];
        } else if (std.mem.startsWith(u8, rest, "//")) {
            rest = aotSkipLine(rest);
        } else if (std.mem.startsWith(u8, rest, "/*")) {
            const after = rest[2..];
            if (end := std.mem.indexOf(u8, after, "*/")) {
                rest = after[end + 2..];
            } else return true;
        } else return rest.len > 0;
    }
}

const printRevisionAndExit = CLI.printRevisionAndExit;
const printVersionAndExit = CLI.printVersionAndExit;

const AUTO_AOT_FLAGS: [3]string = [ "--aot", "--aot-allow-code-from-disk", "--aot-program-file" ];
const RUN_AOT_FLAGS: [2]string = [ "--aot", "--aot-allow-code-from-disk" ];
const BUILD_AOT_FLAGS: [6]string = [
    "--aot",
    "--aot-allow-code-from-disk",
    "--aot-harden",
    "--aot-huge-heap",
    "--aot-order",
    "--aot-record-order",
];

fn aotNormalizeName(input: []const u8, buf: []u8): []const u8 {
    let n: usize = 0;
    let i: usize = 0;
    while (i < input.len && n < buf.len) : (i += 1) {
        const c = input[i];
        if (c == '-' || c == '_') continue;
        buf[n] = std.ascii.toLower(c);
        n += 1;
    }
    return buf[0..n];
}

fn aotEditDistance(a: []const u8, b: []const u8): usize {
    if (a.len >= 256 || b.len >= 256) return 999;
    let prev: [256]usize = undefined;
    let curr: [256]usize = undefined;
    let j: usize = 0;
    while (j <= b.len) : (j += 1) {
        prev[j] = j;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        curr[0] = i + 1;
        j = 0;
        while (j < b.len) : (j += 1) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            let best = del;
            if (ins < best) best = ins;
            if (sub < best) best = sub;
            curr[j + 1] = best;
        }
        j = 0;
        while (j <= b.len) : (j += 1) {
            prev[j] = curr[j];
        }
    }
    return prev[b.len];
}

fn aotSuggestFromSlice(written: []const u8, candidates: []const string): string? {
    let w_buf: [256]u8 = undefined;
    const w = aotNormalizeName(written, &w_buf);
    const raw_furthest = w.len / 3;
    const furthest: usize = if (raw_furthest < 1) 1 else if (raw_furthest > 3) 3 else raw_furthest;
    let best: string? = null;
    let best_dist: usize = 999;
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        let c_buf: [256]u8 = undefined;
        const c = aotNormalizeName(candidates[i], &c_buf);
        const dist = aotEditDistance(w, c);
        if (dist <= furthest && dist < best_dist) {
            best = candidates[i];
            best_dist = dist;
        }
    }
    return best;
}

struct AotSuggestState {
    best: string? = null,
    best_dist: usize = 999,
}

fn aotSuggestFromParams(w: []const u8, furthest: usize, params: []const ParamType, state: *AotSuggestState) {
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        const param = params[i];
        if (param.id.msg.len == 0) continue;
        if (l := param.names.long) {
            let c_buf: [256]u8 = undefined;
            const c = aotNormalizeName(l, &c_buf);
            const dist = aotEditDistance(w, c);
            if (dist <= furthest && dist < state.best_dist) {
                state.best = l;
                state.best_dist = dist;
            }
        }
    }
}

fn aotParamLongEqSlice(name: []const u8, params: []const ParamType): bool {
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        if (l := params[i].names.long) {
            if (strings.eql(l, name)) return true;
        }
    }
    return false;
}

fn aotParamMatchesSlice(name: []const u8, params: []const ParamType): bool {
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        if (params[i].names.matchesLong(name)) return true;
    }
    return false;
}

fn aotFlagLoadsCode(name: []const u8): bool {
    return strings.eqlComptime(name, "watch") ||
        strings.eqlComptime(name, "hot") ||
        strings.eqlComptime(name, "preload") ||
        strings.eqlComptime(name, "require") ||
        strings.eqlComptime(name, "import") ||
        strings.eqlComptime(name, "eval") ||
        strings.eqlComptime(name, "print") ||
        strings.eqlComptime(name, "trace-events-enabled") ||
        strings.eqlComptime(name, "trace-event-categories") ||
        strings.eqlComptime(name, "trace-event-file-pattern") ||
        strings.eqlComptime(name, "trace-env") ||
        strings.eqlComptime(name, "trace-env-js-stack") ||
        strings.eqlComptime(name, "trace-exit");
}

fn rejectUnknownFlags(cmd: Command.Tag, unknown: []const clap.UnknownLongFlag) {
    @branchHint(.cold);
    const valid_cmd = cmd == .AutoCommand || cmd == .RunCommand || cmd == .TestCommand || cmd == .BuildCommand;
    if (!valid_cmd) return;

    let i: usize = 0;
    while (i < unknown.len) : (i += 1) {
        if (strings.eqlComptime(unknown[i].name, "aot-program-file")) {
            Output.errGeneric(
                "--aot-program-file has to be the first argument: bun --aot-program-file \\<path\\> [arguments of the program]\nnote: other flags of Bun go in BUN_OPTIONS, or in --compile-exec-argv when you compile",
                .{},
            );
            Global.exit(1);
        }
    }

    const is_build = cmd == .BuildCommand;
    const list_str: string = if (cmd == .AutoCommand)
        "--aot, --aot-allow-code-from-disk, --aot-program-file"
    else if (is_build)
        "--aot, --aot-allow-code-from-disk, --aot-harden, --aot-huge-heap, --aot-order, --aot-record-order"
    else
        "--aot, --aot-allow-code-from-disk";

    i = 0;
    while (i < unknown.len) : (i += 1) {
        const flag = unknown[i];
        if (!strings.hasPrefixComptime(flag.name, "aot")) continue;

        const matches_other = if (is_build)
            aotParamLongEqSlice(flag.name, &auto_params)
        else
            (aotParamLongEqSlice(flag.name, &build_only_params) || aotParamLongEqSlice(flag.name, &hidden_aot_params));

        if (matches_other) {
            if (flag.is_from_bun_options) continue;
            const other_commands: string = if (is_build) "bun run and bun test" else "bun build";
            Output.errGeneric("--{s} is only valid with {s}. The --aot flags for this command are {s}", .{ flag.name, other_commands, list_str });
            Global.exit(1);
        }

        const sugg: string? = if (cmd == .AutoCommand)
            aotSuggestFromSlice(flag.name, &AUTO_AOT_FLAGS)
        else if (is_build)
            aotSuggestFromSlice(flag.name, &BUILD_AOT_FLAGS)
        else
            aotSuggestFromSlice(flag.name, &RUN_AOT_FLAGS);

        if (s := sugg) {
            Output.errGeneric("unknown flag --{s}. Did you mean {s}? The --aot flags for this command are {s}", .{ flag.name, s, list_str });
        } else {
            Output.errGeneric("unknown flag --{s}. The --aot flags for this command are {s}", .{ flag.name, list_str });
        }
        Global.exit(1);
    }
}

fn rejectUnknownCompileFlags(is_compile_cmd: bool, unknown: []const clap.UnknownLongFlag, has_build_no_script: bool) {
    @branchHint(.cold);
    let target_name: string? = null;
    let i: usize = 0;
    while (i < unknown.len) : (i += 1) {
        const f = unknown[i];
        if (!f.is_from_bun_options &&
            !strings.eqlComptime(f.name, "no-aot") &&
            !script_or_command.isFlagOfBunBeforeCommand(f.name))
        {
            target_name = f.name;
            break;
        }
    }
    if (target_name == null && has_build_no_script) {
        target_name = "no-script";
    }
    if (target_name == null) return;

    const fname = target_name.?;
    const command_name: string = if (is_compile_cmd) "compile" else "build";
    const is_of_bun = aotParamMatchesSlice(fname, &auto_params);

    if (strings.eqlComptime(fname, "preload") || strings.eqlComptime(fname, "require") || strings.eqlComptime(fname, "import")) {
        Output.errGeneric("unknown flag --{s}\nnote: import that file from the entry point", .{fname});
        Global.exit(1);
    }
    if (is_of_bun && !aotFlagLoadsCode(fname)) {
        Output.errGeneric("unknown flag --{s}\nnote: flags for the executable go in --compile-exec-argv", .{fname});
        Global.exit(1);
    }
    if (!is_of_bun) {
        let w_buf: [256]u8 = undefined;
        const w = aotNormalizeName(fname, &w_buf);
        const raw_furthest = w.len / 3;
        const furthest: usize = if (raw_furthest < 1) 1 else if (raw_furthest > 3) 3 else raw_furthest;
        let state = AotSuggestState{};
        aotSuggestFromParams(w, furthest, &build_only_params, &state);
        if (is_compile_cmd) {
            aotSuggestFromParams(w, furthest, &compile_only_params, &state);
        }
        aotSuggestFromParams(w, furthest, &transpiler_params_, &state);
        aotSuggestFromParams(w, furthest, &base_params_, &state);
        if (s := state.best) {
            Output.errGeneric("unknown flag --{s}. Did you mean --{s}?", .{ fname, s });
            Global.exit(1);
        }
    }
    Output.errGeneric("unknown flag --{s}\nnote: run 'bun {s} --help' to list the flags", .{ fname, command_name });
    Global.exit(1);
}
