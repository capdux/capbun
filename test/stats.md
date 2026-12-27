# CP-Bun 多版本测试进度账本（由 `test/stats.db` 自动生成）

> **单一事实源**：`test/stats.db`（WAL SQLite） | **当前活跃版本**：`v1.5.0` | **生成时间**：2026-12-27T22:04:38Z
> 请勿手工编辑本文件；使用 `python3 scripts/stats_db.py run|record|report` 更新。

## 一、版本总览

| 版本 | 上游 Ref | CP Commit | 总文件 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| `1.5.0` | `bun-v1.5.0` | `99632f2ebbc` | 4833 | 2233 | 325 | 1648 | 0 |
| `1.4.5` | `bun-v1.4.5` | `99632f2ebbc` | 2348 | 2342 | 0 | 6 | 0 |

## 二、v1.5.0 目录分布（按失败/待测排序）

| 目录 | 总数 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `test/js/node/` | 441 | 307 | 103 | 3 | 0 |
| `test/js/bun/` | 677 | 515 | 95 | 4 | 0 |
| `test/cli/install/` | 115 | 73 | 36 | 0 | 0 |
| `test/js/web/` | 199 | 165 | 32 | 0 | 0 |
| `test/bundler/` | 112 | 31 | 10 | 32 | 0 |
| `test/bundler/transpiler/` | 28 | 16 | 8 | 1 | 0 |
| `test/js/sql/` | 90 | 83 | 6 | 0 | 0 |
| `test/cli/run/` | 46 | 37 | 5 | 2 | 0 |
| `test/cli/test/` | 25 | 17 | 5 | 3 | 0 |
| `test/js/valkey/` | 15 | 9 | 5 | 0 | 0 |
| `test/bake/` | 6 | 2 | 3 | 0 | 0 |
| `test/internal/` | 57 | 19 | 3 | 4 | 0 |
| `test/cli/hot/` | 4 | 2 | 2 | 0 | 0 |
| `test/cli/` | 23 | 7 | 1 | 14 | 0 |
| `test/cli/compile/` | 5 | 0 | 1 | 1 | 0 |
| `test/cli/init/` | 1 | 0 | 1 | 0 | 0 |
| `test/cli/inspect/` | 9 | 5 | 1 | 1 | 0 |
| `test/cli/watch/` | 3 | 1 | 1 | 0 | 0 |
| `test/integration/bun-types/` | 4 | 3 | 1 | 0 | 0 |
| `test/js/first_party/` | 24 | 13 | 1 | 0 | 0 |
| `test/js/workerd/` | 3 | 1 | 1 | 0 | 0 |
| `test/napi/` | 6 | 2 | 1 | 3 | 0 |
| `test/napi/node-napi-tests/` | 55 | 54 | 1 | 0 | 0 |
| `test/regression/issue/` | 431 | 424 | 1 | 0 | 0 |
| `test/v8/` | 1 | 0 | 1 | 0 | 0 |
| `test/` | 1 | 1 | 0 | 0 | 0 |
| `test/aot/` | 1487 | 171 | 0 | 1316 | 0 |
| `test/aot/analysis-scaling/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/backend-packages/` | 8 | 0 | 0 | 8 | 0 |
| `test/aot/backend/` | 2 | 0 | 0 | 2 | 0 |
| `test/aot/build-scaling/` | 7 | 0 | 0 | 7 | 0 |
| `test/aot/builtins/` | 19 | 0 | 0 | 19 | 0 |
| `test/aot/cli/` | 17 | 0 | 0 | 17 | 0 |
| `test/aot/compiler/` | 13 | 0 | 0 | 13 | 0 |
| `test/aot/engine/` | 109 | 0 | 0 | 109 | 0 |
| `test/aot/fold/` | 1 | 1 | 0 | 0 | 0 |
| `test/aot/frameworks/` | 4 | 0 | 0 | 4 | 0 |
| `test/aot/harness/` | 2 | 2 | 0 | 0 | 0 |
| `test/aot/load/` | 9 | 0 | 0 | 9 | 0 |
| `test/aot/loader/` | 15 | 11 | 0 | 4 | 0 |
| `test/aot/perf/` | 14 | 1 | 0 | 13 | 0 |
| `test/aot/real-apps/` | 1 | 1 | 0 | 0 | 0 |
| `test/aot/resolver/` | 11 | 11 | 0 | 0 | 0 |
| `test/aot/runner-suites/` | 35 | 0 | 0 | 35 | 0 |
| `test/aot/servers/` | 8 | 0 | 0 | 8 | 0 |
| `test/aot/tools/` | 4 | 0 | 0 | 4 | 0 |
| `test/aot/trimmed-against-whole/` | 1 | 0 | 0 | 1 | 0 |
| `test/aot/trimmed-is-whole/` | 6 | 0 | 0 | 6 | 0 |
| `test/bake/dev/` | 21 | 9 | 0 | 0 | 0 |
| `test/bundler/css/` | 9 | 8 | 0 | 0 | 0 |
| `test/bundler/esbuild/` | 13 | 4 | 0 | 0 | 0 |
| `test/bundler/resolver/` | 3 | 3 | 0 | 0 | 0 |
| `test/bundler/trim-by-use/` | 16 | 0 | 0 | 0 | 0 |
| `test/bundler/trim-runtime-icu/` | 1 | 0 | 0 | 1 | 0 |
| `test/cli/bake/` | 1 | 0 | 0 | 0 | 0 |
| `test/cli/check/` | 281 | 17 | 0 | 1 | 0 |
| `test/cli/create/` | 1 | 0 | 0 | 1 | 0 |
| `test/cli/env/` | 2 | 2 | 0 | 0 | 0 |
| `test/cli/format/` | 16 | 9 | 0 | 0 | 0 |
| `test/cli/lint/` | 32 | 14 | 0 | 0 | 0 |
| `test/config/bunfig/` | 2 | 1 | 0 | 0 | 0 |
| `test/integration/bun-lambda/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/datadog-pprof/` | 1 | 0 | 0 | 0 | 0 |
| `test/integration/esbuild/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/expo-app/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/jsdom/` | 1 | 0 | 0 | 0 | 0 |
| `test/integration/mysql2/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/nest/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/next-pages/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/pprof/` | 1 | 0 | 0 | 0 | 0 |
| `test/integration/sass/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/sharp/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/svelte/` | 2 | 2 | 0 | 0 | 0 |
| `test/integration/typegraphql/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/vite-build/` | 1 | 1 | 0 | 0 | 0 |
| `test/internal/builtins-table/` | 33 | 1 | 0 | 0 | 0 |
| `test/internal/source-lints/` | 51 | 21 | 0 | 0 | 0 |
| `test/internal/trim/` | 22 | 0 | 0 | 1 | 0 |
| `test/js/deno/` | 16 | 16 | 0 | 0 | 0 |
| `test/js/junit-reporter/` | 1 | 0 | 0 | 0 | 0 |
| `test/js/third_party/` | 120 | 109 | 0 | 0 | 0 |
| `test/packages/registry/` | 4 | 4 | 0 | 0 | 0 |
| `test/packages/s3-server/` | 11 | 11 | 0 | 0 | 0 |
| `test/regression/` | 2 | 2 | 0 | 0 | 0 |
| `test/snippets/` | 1 | 1 | 0 | 0 | 0 |

## 三、v1.5.0 失败 / 超时明细

| 状态 | 文件 | Pass/Fail | 说明 |
| :--- | :--- | :---: | :--- |
| `FAIL` | `test/bundler/bun-build-api-dts.test.ts` | 0/32 |  |
| `FAIL` | `test/bundler/bundler_string.test.ts` | 66/3 | missing:filenamify |
| `FAIL` | `test/bundler/compile-interrupted.test.ts` | 2/5 |  |
| `FAIL` | `test/bundler/html-import-manifest.test.ts` | 13/15 | missing:source-map |
| `FAIL` | `test/bundler/metafile.test.ts` | 62/24 |  |
| `FAIL` | `test/bundler/transpiler/template-literal.test.ts` | 1/9 |  |
| `FAIL` | `test/bundler/transpiler/transpiler.test.js` | 0/0 |  |
| `FAIL` | `test/bundler/transpiler/ts-use-define-for-class-fields.test.ts` | 20/14 |  |
| `FAIL` | `test/cli/init/init.test.ts` | 7/19 |  |
| `FAIL` | `test/cli/install/bun-install-native-binlink.test.ts` | 22/9 |  |
| `FAIL` | `test/internal/build-cli-config-flags.test.ts` | 0/0 |  |
| `FAIL` | `test/internal/builtin-parser.test.ts` | 34/34 |  |
| `FAIL` | `test/js/bun/archive-golden/archive-golden.test.ts` | 27/25 |  |
| `FAIL` | `test/js/bun/bun-object/deep-equals.test.ts` | 144/135 |  |
| `FAIL` | `test/js/bun/css/color.test.ts` | 1076/77 |  |
| `FAIL` | `test/js/bun/css/css.test.ts` | 0/0 |  |
| `FAIL` | `test/js/bun/globals.test.js` | 20/4 |  |
| `FAIL` | `test/js/bun/http/bun-serve-headers.test.ts` | 24/33 |  |
| `FAIL` | `test/js/bun/http/bun-serve-html-hot-reload-drop.test.ts` | 1/2 |  |
| `FAIL` | `test/js/bun/http/fetch-file-upload.test.ts` | 18/18 |  |
| `FAIL` | `test/js/bun/http/serve-epoll-add-fail.test.ts` | 7/1 |  |
| `FAIL` | `test/js/bun/image/image.test.ts` | 133/12 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-blocks.test.ts` | 76/33 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-rules-many.test.ts` | 17/7 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-rules-progressive.test.ts` | 37/3 |  |
| `FAIL` | `test/js/bun/image/webp-golden/webp-golden.test.ts` | 2/5 |  |
| `FAIL` | `test/js/bun/image/webp-golden/webp-rules.test.ts` | 64/4 |  |
| `FAIL` | `test/js/bun/jsc-stress/fixtures/simd-baseline.test.ts` | 107/45 |  |
| `FAIL` | `test/js/bun/jsc/webkit-upgrade-2a7d2c3b26.test.ts` | 15/1 |  |
| `FAIL` | `test/js/bun/md/md-edge-cases.test.ts` | 0/1 |  |
| `FAIL` | `test/js/bun/net/tls-reject-before-client-cert.test.ts` | 65/63 |  |
| `FAIL` | `test/js/bun/perf_hooks/histogram.test.ts` | 57/41 |  |
| `FAIL` | `test/js/bun/resolve/build-error.test.ts` | 9/10 |  |
| `FAIL` | `test/js/bun/resolve/query-with-a-slash.test.ts` | 2/19 |  |
| `FAIL` | `test/js/bun/resolve/require-esm-while-loading.test.ts` | 19/2 |  |
| `FAIL` | `test/js/bun/s3/s3-list-encode-overflow.test.ts` | 37/25 |  |
| `FAIL` | `test/js/bun/test/expect-extend.test.js` | 33/89 |  |
| `FAIL` | `test/js/bun/test/jest-each.test.ts` | 25/10 |  |
| `FAIL` | `test/js/bun/test/mock/macros-beside-tests.test.ts` | 2/2 |  |
| `FAIL` | `test/js/bun/toml/toml.test.ts` | 0/0 |  |
| `FAIL` | `test/js/bun/transpiler/repl-transform.test.ts` | 41/33 |  |
| `FAIL` | `test/js/bun/util/zstd-golden/zstd-golden-mixed.test.ts` | 0/16 |  |
| `FAIL` | `test/js/bun/util/zstd-golden/zstd-golden.test.ts` | 2/8 |  |
| `FAIL` | `test/js/bun/webview/webview-chrome.test.ts` | 9/51 |  |
| `FAIL` | `test/js/first_party/undici/undici.test.ts` | 6/73 |  |
| `FAIL` | `test/js/node/assert/deep-equal.test.ts` | 384/118 | UBSan 崩溃消除 -> **384 pass / 118 fail**, +22 pass, 767 expect( |
| `FAIL` | `test/js/node/crypto/crypto-rsa.test.js` | 29/16 |  |
| `FAIL` | `test/js/node/crypto/crypto.test.ts` | 410/57 |  |
| `FAIL` | `test/js/node/crypto/x509.test.ts` | 37/25 |  |
| `FAIL` | `test/js/node/fs/cp.test.ts` | 48/1 |  |
| `FAIL` | `test/js/node/fs/fs-stat-seccomp-linux.test.ts` | 22/6 |  |
| `FAIL` | `test/js/node/http/node-fetch.test.js` | 63/25 |  |
| `FAIL` | `test/js/node/http/node-http-agent-free-socket.test.ts` | 1/12 |  |
| `FAIL` | `test/js/node/http/node-http-incoming-message-own-keys.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-own-accessors-on-an-exchange.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/http/node-http-own-keys-through-an-exchange.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-parser.test.ts` | 114/68 | wall_timeout after passing tests through ConnectionsList |
| `FAIL` | `test/js/node/http/node-http-request-end-reads-its-socket.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/inspector/inspector.test.ts` | 14/13 |  |
| `FAIL` | `test/js/node/perf_hooks/perf_hooks.test.ts` | 18/8 |  |
| `FAIL` | `test/js/node/process/process-exit-hook.test.ts` | 0/9 |  |
| `FAIL` | `test/js/node/process/process-nexttick-is-native-code.test.ts` | 9/2 |  |
| `FAIL` | `test/js/node/timers/node-timers.test.ts` | 36/5 |  |
| `FAIL` | `test/js/node/tls/node-tls-cert.test.ts` | 80/14 |  |
| `FAIL` | `test/js/node/visible-surface.test.ts` | 1/2 |  |
| `FAIL` | `test/js/node/vm/vm-proxy-in-global-prototype.test.ts` | 13/2 | prebuilt WebKit 5488984d forbids Proxy in global prototype chain |
| `FAIL` | `test/js/node/zlib/fuzzed/brotli.test.ts` | 1/48 |  |
| `FAIL` | `test/js/node/zlib/fuzzed/unzstd.test.ts` | 2/47 |  |
| `FAIL` | `test/js/node/zlib/zlib-golden/zlib-golden-steps.test.ts` | 2/4 |  |
| `FAIL` | `test/js/node/zlib/zlib-golden/zlib-golden-whole.test.ts` | 2/5 |  |
| `FAIL` | `test/js/sql/sql-options.test.ts` | 0/0 |  |
| `FAIL` | `test/js/valkey/reliability/error-handling.test.ts` | 151/124 |  |
| `FAIL` | `test/js/valkey/valkey-tls-verify.test.ts` | 20/24 |  |
| `FAIL` | `test/js/web/fetch/fetch-abort-stream-body.test.ts` | 85/14 |  |
| `FAIL` | `test/js/web/fetch/fetch.tls.wildcard.test.ts` | 206/41 |  |
| `FAIL` | `test/js/web/fetch/headers.test.ts` | 149/19 | SEGV 彻底消除 -> 143 pass / 25 fail, 2,189 expect( |
| `FAIL` | `test/js/web/html/FormData-multipart-serialization.test.ts` | 5/1 |  |
| `FAIL` | `test/regression/issue/cyclic-imports-async-bundler.test.js` | 0/1 |  |
| `FAIL` | `test/v8/v8.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/bake/app-options.test.ts` | 5/6 |  |
| `TIMEOUT` | `test/bake/deinitialization.test.ts` | 10/5 |  |
| `TIMEOUT` | `test/bake/serve-plugins-dev-server.test.ts` | 4/5 |  |
| `TIMEOUT` | `test/bundler/bun-build-dts.test.ts` | 9/45 |  |
| `TIMEOUT` | `test/bundler/cli.test.ts` | 19/6 |  |
| `TIMEOUT` | `test/bundler/compile-asset-bunfs.test.ts` | 0/3 |  |
| `TIMEOUT` | `test/bundler/compile-corrupted-embed.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/bundler/compile-embedded-root-is-a-read-only-folder.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/bundler/transpiler/decorators.test.ts` | 34/8 |  |
| `TIMEOUT` | `test/bundler/transpiler/es-decorators.test.ts` | 35/9 |  |
| `TIMEOUT` | `test/bundler/transpiler/jsx-tsconfig-react-jsx.test.ts` | 7/27 |  |
| `TIMEOUT` | `test/bundler/transpiler/language.test.ts` | 11/22 |  |
| `TIMEOUT` | `test/bundler/transpiler/preserve-use-strict-cjs.test.ts` | 12/2 |  |
| `TIMEOUT` | `test/cli/bun.test.ts` | 55/33 |  |
| `TIMEOUT` | `test/cli/compile/compile.test.ts` | 0/10 |  |
| `TIMEOUT` | `test/cli/hot/hot.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/hot/installed-package.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/inspect/compile-bytecode-tooling.test.ts` | 2/2 |  |
| `TIMEOUT` | `test/cli/install/bun-add.test.ts` | 46/23 |  |
| `TIMEOUT` | `test/cli/install/bun-audit.test.ts` | 9/51 |  |
| `TIMEOUT` | `test/cli/install/bun-install-env-file.test.ts` | 7/35 |  |
| `TIMEOUT` | `test/cli/install/bun-install-git-deps.test.ts` | 4/54 |  |
| `TIMEOUT` | `test/cli/install/bun-install-lifecycle-scripts.test.ts` | 4/35 |  |
| `TIMEOUT` | `test/cli/install/bun-install-link-path.test.ts` | 14/32 |  |
| `TIMEOUT` | `test/cli/install/bun-install-package-extensions.test.ts` | 10/31 |  |
| `TIMEOUT` | `test/cli/install/bun-install-patch.test.ts` | 17/19 |  |
| `TIMEOUT` | `test/cli/install/bun-install-registry.test.ts` | 4/14 |  |
| `TIMEOUT` | `test/cli/install/bun-install-retry.test.ts` | 8/1 |  |
| `TIMEOUT` | `test/cli/install/bun-install-security-provider.test.ts` | 15/1 |  |
| `TIMEOUT` | `test/cli/install/bun-install-streaming-extract.test.ts` | 4/6 |  |
| `TIMEOUT` | `test/cli/install/bun-install-without-fd-paths.test.ts` | 0/6 |  |
| `TIMEOUT` | `test/cli/install/bun-install.test.ts` | 6/6 |  |
| `TIMEOUT` | `test/cli/install/bun-link.test.ts` | 18/19 |  |
| `TIMEOUT` | `test/cli/install/bun-lockb.test.ts` | 2/10 |  |
| `TIMEOUT` | `test/cli/install/bun-pack.test.ts` | 23/24 |  |
| `TIMEOUT` | `test/cli/install/bun-pm-cache-pack.test.ts` | 0/128 |  |
| `TIMEOUT` | `test/cli/install/bun-pm-diff.test.ts` | 0/5 |  |
| `TIMEOUT` | `test/cli/install/bun-pm-pkg.test.ts` | 31/38 |  |
| `TIMEOUT` | `test/cli/install/bun-pm.test.ts` | 10/31 |  |
| `TIMEOUT` | `test/cli/install/bun-publish.test.ts` | 19/26 |  |
| `TIMEOUT` | `test/cli/install/bun-update-lockfile-sync.test.ts` | 15/13 |  |
| `TIMEOUT` | `test/cli/install/bun-update-transitive.test.ts` | 7/20 |  |
| `TIMEOUT` | `test/cli/install/bun-workspaces.test.ts` | 11/31 |  |
| `TIMEOUT` | `test/cli/install/bunx.test.ts` | 30/0 |  |
| `TIMEOUT` | `test/cli/install/config-precedence.test.ts` | 50/15 |  |
| `TIMEOUT` | `test/cli/install/migration/migrate.test.ts` | 17/16 |  |
| `TIMEOUT` | `test/cli/install/migration/pnpm-lock-v9.test.ts` | 14/71 |  |
| `TIMEOUT` | `test/cli/install/migration/yarn-berry.test.ts` | 0/84 |  |
| `TIMEOUT` | `test/cli/install/migration/yarn-lock-migration.test.ts` | 5/53 |  |
| `TIMEOUT` | `test/cli/install/nested-overrides.test.ts` | 5/45 |  |
| `TIMEOUT` | `test/cli/install/npmrc.test.ts` | 68/66 |  |
| `TIMEOUT` | `test/cli/install/symlink-path-traversal.test.ts` | 7/9 |  |
| `TIMEOUT` | `test/cli/install/tarball-golden/bun-install-tarball-golden.test.ts` | 2/7 |  |
| `TIMEOUT` | `test/cli/run/filter-workspace.test.ts` | 57/3 |  |
| `TIMEOUT` | `test/cli/run/preload-test.test.js` | 8/7 |  |
| `TIMEOUT` | `test/cli/run/require-cache.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/run/run-crash-handler.test.ts` | 2/7 |  |
| `TIMEOUT` | `test/cli/run/transpiler-cache.test.ts` | 18/1 |  |
| `TIMEOUT` | `test/cli/test/bun-test.test.ts` | 20/2 |  |
| `TIMEOUT` | `test/cli/test/coverage.test.ts` | 25/13 |  |
| `TIMEOUT` | `test/cli/test/isolation.test.ts` | 13/10 |  |
| `TIMEOUT` | `test/cli/test/parallel.test.ts` | 9/7 |  |
| `TIMEOUT` | `test/cli/test/test-environment.test.ts` | 0/31 |  |
| `TIMEOUT` | `test/cli/watch/watch.test.ts` | 6/0 |  |
| `TIMEOUT` | `test/integration/bun-types/bun-types.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/internal/export-lists-of-both-texts-of-modules.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/bun/archive-zip/archive-zip.test.ts` | 31/325 |  |
| `TIMEOUT` | `test/js/bun/archive.test.ts` | 54/30 |  |
| `TIMEOUT` | `test/js/bun/compile/jit-policy.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/bun/cron/in-process-cron.test.ts` | 17/0 |  |
| `TIMEOUT` | `test/js/bun/css/css-loader.test.ts` | 4/17 |  |
| `TIMEOUT` | `test/js/bun/dns/dns-interleave.test.ts` | 18/3 |  |
| `TIMEOUT` | `test/js/bun/ffi/cc.test.ts` | 2/11 |  |
| `TIMEOUT` | `test/js/bun/ffi/ffi.test.js` | 48/2 |  |
| `TIMEOUT` | `test/js/bun/gc/gc-controller-cadence.test.ts` | 2/12 |  |
| `TIMEOUT` | `test/js/bun/glob/match.test.ts` | 495/12 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-args.test.ts` | 85/17 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-file.test.ts` | 173/14 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-html.test.ts` | 16/3 |  |
| `TIMEOUT` | `test/js/bun/http/bun-server.test.ts` | 40/6 |  |
| `TIMEOUT` | `test/js/bun/http/node-http-pipeline-callbacks.test.ts` | 10/61 |  |
| `TIMEOUT` | `test/js/bun/http/serve-direct-readable-stream.test.ts` | 76/7 |  |
| `TIMEOUT` | `test/js/bun/http/serve-http2-lifecycle.test.ts` | 2/16 |  |
| `TIMEOUT` | `test/js/bun/http/serve-http3.test.ts` | 54/6 | `us_socket_group_deinit` C 断言彻底消除，推进至 L3251+ |
| `TIMEOUT` | `test/js/bun/http/serve-reused-response.test.ts` | 11/9 |  |
| `TIMEOUT` | `test/js/bun/image/image-adversarial.test.ts` | 35/7 |  |
| `TIMEOUT` | `test/js/bun/image/png-golden/png-rules-image.test.ts` | 24/5 |  |
| `TIMEOUT` | `test/js/bun/import-attributes/import-attributes.test.ts` | 18/16 |  |
| `TIMEOUT` | `test/js/bun/io/bun-write.test.js` | 43/19 |  |
| `TIMEOUT` | `test/js/bun/jsc-stress/jsc-stress.test.ts` | 38/0 |  |
| `TIMEOUT` | `test/js/bun/jsc/bun-jsc.test.ts` | 56/24 |  |
| `TIMEOUT` | `test/js/bun/jsonl/jsonl-parse.test.ts` | 47/0 |  |
| `TIMEOUT` | `test/js/bun/net/socket-syscall-fault.test.ts` | 0/3 |  |
| `TIMEOUT` | `test/js/bun/net/tls-close-notify-backpressure.test.ts` | 9/2 |  |
| `TIMEOUT` | `test/js/bun/repl/repl.test.ts` | 37/5 |  |
| `TIMEOUT` | `test/js/bun/resolve/commonjs-file-runs-once.test.ts` | 26/16 |  |
| `TIMEOUT` | `test/js/bun/resolve/commonjs-import-order.test.ts` | 6/11 |  |
| `TIMEOUT` | `test/js/bun/resolve/import-of-a-file-url-with-a-query.test.ts` | 1/11 |  |
| `TIMEOUT` | `test/js/bun/resolve/import-of-a-module-being-evaluated.test.ts` | 2/0 |  |
| `TIMEOUT` | `test/js/bun/resolve/resolve-error.test.ts` | 33/3 |  |
| `TIMEOUT` | `test/js/bun/s3/s3-connection-close.test.ts` | 7/6 |  |
| `TIMEOUT` | `test/js/bun/s3/s3-upload-abort.test.ts` | 9/6 |  |
| `TIMEOUT` | `test/js/bun/s3/s3.test.ts` | 197/1 |  |
| `TIMEOUT` | `test/js/bun/shell/bunshell.test.ts` | 93/15 |  |
| `TIMEOUT` | `test/js/bun/shell/shelloutput.test.ts` | 3/0 | wall_timeout after 3 passing tests |
| `TIMEOUT` | `test/js/bun/spawn/spawn-cgroup.test.ts` | 1/12 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-pipe-leak.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-pipe-start-error.test.ts` | 12/3 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-stdin-readable-stream.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-stdio-syscall-error.test.ts` | 10/2 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn.ipc.test.ts` | 21/5 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn.test.ts` | 17/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawnSync.test.ts` | 14/0 | 14/14 pass before 4-8 GiB Buffer length limit test (timeout=120s) |
| `TIMEOUT` | `test/js/bun/sqlite/sqlite.test.js` | 236/4 |  |
| `TIMEOUT` | `test/js/bun/test/bun_test.test.ts` | 6/1 |  |
| `TIMEOUT` | `test/js/bun/test/expect-deferred.test.ts` | 0/5 |  |
| `TIMEOUT` | `test/js/bun/test/expect.test.js` | 64/23 |  |
| `TIMEOUT` | `test/js/bun/test/import-meta-env.test.ts` | 0/206 |  |
| `TIMEOUT` | `test/js/bun/test/mock-fn.test.js` | 482/311 | 4 类断言崩溃全消除 -> **509 pass / 335 fail**, 39,142 expect( |
| `TIMEOUT` | `test/js/bun/test/mock/mock-hoist.test.ts` | 9/39 |  |
| `TIMEOUT` | `test/js/bun/test/mock/mock-module.test.ts` | 28/15 |  |
| `TIMEOUT` | `test/js/bun/test/printing/diffexample.test.ts` | 5/3 |  |
| `TIMEOUT` | `test/js/bun/test/printing/dom-nodes.test.ts` | 15/64 |  |
| `TIMEOUT` | `test/js/bun/typescript/type-export.test.ts` | 5/5 |  |
| `TIMEOUT` | `test/js/bun/util/inspect-error.test.js` | 43/2 |  |
| `TIMEOUT` | `test/js/bun/util/uncaught-error-trace.test.ts` | 14/19 |  |
| `TIMEOUT` | `test/js/bun/util/zstd.test.ts` | 4/2 |  |
| `TIMEOUT` | `test/js/bun/websocket/websocket-server-upgrade-early-frames.test.ts` | 11/5 |  |
| `TIMEOUT` | `test/js/bun/webview/webview-chrome-pipe.test.ts` | 8/0 |  |
| `TIMEOUT` | `test/js/node/async_hooks/AsyncLocalStorage.test.ts` | 11/0 |  |
| `TIMEOUT` | `test/js/node/child_process/child_process.test.ts` | 7/9 |  |
| `TIMEOUT` | `test/js/node/child_process/child_process_ipc_handle.test.ts` | 7/1 |  |
| `TIMEOUT` | `test/js/node/cluster.test.ts` | 6/5 |  |
| `TIMEOUT` | `test/js/node/crypto/crypto.key-objects.test.ts` | 98/16 |  |
| `TIMEOUT` | `test/js/node/diagnostics_channel/diagnostics_channel.test.ts` | 16/42 |  |
| `TIMEOUT` | `test/js/node/disallow-code-generation-from-strings.test.ts` | 1/7 |  |
| `TIMEOUT` | `test/js/node/dns/dns-lookup-keepalive.test.ts` | 4/6 |  |
| `TIMEOUT` | `test/js/node/fs/fs-oom.test.ts` | 10/5 |  |
| `TIMEOUT` | `test/js/node/fs/fs.test.ts` | 116/0 |  |
| `TIMEOUT` | `test/js/node/http/node-http-accessors-added-between-a-socket-and-their-owner.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-accessors-added-under-names-that-a-response-stores.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-backpressure.test.ts` | 28/3 |  |
| `TIMEOUT` | `test/js/node/http/node-http-closed-response.test.ts` | 0/6 |  |
| `TIMEOUT` | `test/js/node/http/node-http-connect.test.ts` | 6/14 |  |
| `TIMEOUT` | `test/js/node/http/node-http-displaced-response.test.ts` | 5/0 |  |
| `TIMEOUT` | `test/js/node/http/node-http-fast-path-regressions.test.ts` | 0/7 |  |
| `TIMEOUT` | `test/js/node/http/node-http-header-value-sends-another-response.test.ts` | 1/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-maxHeadersCount.test.ts` | 67/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-proxy-traps.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-receivers-that-are-no-messages.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-replaced-accessors-of-a-socket.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-req-socket-pause.test.ts` | 4/6 |  |
| `TIMEOUT` | `test/js/node/http/node-http-reset-behind-end.test.ts` | 0/4 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-abort-events.test.ts` | 101/31 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-close-drain.test.ts` | 27/7 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-socket-end-drain.test.ts` | 26/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-uses-the-members-of-its-socket.test.ts` | 3/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-state-through-an-heir-and-a-proxy.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-timeouts-under-fake-timers.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-transfer-encoding.test.ts` | 82/25 |  |
| `TIMEOUT` | `test/js/node/http/node-http-upgrade-body.test.ts` | 15/20 |  |
| `TIMEOUT` | `test/js/node/http/node-http-what-a-changed-member-throws-while-a-request-ends.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/http/node-https-server.test.ts` | 40/31 |  |
| `TIMEOUT` | `test/js/node/http/probes/node-http-probes.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/http2/h2-conformance.test.ts` | 9/11 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2-client-close.test.ts` | 7/14 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2-streams-rehash.test.ts` | 5/3 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2.test.js` | 182/11 |  |
| `TIMEOUT` | `test/js/node/late-modules-read-by-name.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/members-of-prototype-objects-for-any-receiver.test.ts` | 1/3 |  |
| `TIMEOUT` | `test/js/node/module/node-module-module.test.js` | 15/21 |  |
| `TIMEOUT` | `test/js/node/module/require-extensions.test.ts` | 11/13 |  |
| `TIMEOUT` | `test/js/node/module/sync-builtin-esm-exports.test.ts` | 0/16 |  |
| `TIMEOUT` | `test/js/node/net/node-net-reset-behind-end.test.ts` | 2/6 |  |
| `TIMEOUT` | `test/js/node/net/node-net-server.test.ts` | 3/5 |  |
| `TIMEOUT` | `test/js/node/net/node-net.test.ts` | 45/2 | wall_timeout after passing tests through #13126 |
| `TIMEOUT` | `test/js/node/process/process-stdin.test.ts` | 12/7 |  |
| `TIMEOUT` | `test/js/node/process/unsettled-top-level-await.test.ts` | 1/4 |  |
| `TIMEOUT` | `test/js/node/quic/quic-endpoint.test.ts` | 0/8 |  |
| `TIMEOUT` | `test/js/node/quic/quic-sni.test.ts` | 13/19 |  |
| `TIMEOUT` | `test/js/node/quic/quic-stream.test.ts` | 9/22 |  |
| `TIMEOUT` | `test/js/node/sqlite/node-sqlite.test.ts` | 124/4 |  |
| `TIMEOUT` | `test/js/node/stream/node-stream-reads-and-messages.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/stream/node-stream.test.js` | 39/28 |  |
| `TIMEOUT` | `test/js/node/tls/default-ca-native-clients.test.ts` | 2/10 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-context.test.ts` | 70/34 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-duplex-end-verify.test.ts` | 45/47 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-internals.test.ts` | 35/36 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-server.test.ts` | 23/8 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-upgrade.test.ts` | 23/7 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-wrapped-socket-close.test.ts` | 7/20 |  |
| `TIMEOUT` | `test/js/node/tls/renegotiation.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/tls/ssl-ctx-cache.test.ts` | 22/5 |  |
| `TIMEOUT` | `test/js/node/tls/test-use-system-ca.test.ts` | 13/0 |  |
| `TIMEOUT` | `test/js/node/tty.test.ts` | 4/9 |  |
| `TIMEOUT` | `test/js/node/v8/capture-stack-trace.test.js` | 63/33 |  |
| `TIMEOUT` | `test/js/node/watch/fs.watch.test.ts` | 29/19 |  |
| `TIMEOUT` | `test/js/node/watch/fs.watchFile.test.ts` | 15/1 |  |
| `TIMEOUT` | `test/js/node/worker_threads/terminate-in-a-message-listener-of-a-worker-that-ends-by-itself.test.ts` | 1/1 |  |
| `TIMEOUT` | `test/js/node/worker_threads/worker_threads.test.ts` | 14/5 |  |
| `TIMEOUT` | `test/js/node/zlib/brotli.test.ts` | 36/143 |  |
| `TIMEOUT` | `test/js/node/zlib/fuzzed/deflate.test.ts` | 1/24 |  |
| `TIMEOUT` | `test/js/node/zlib/fuzzed/unbrotli.test.ts` | 1/33 |  |
| `TIMEOUT` | `test/js/node/zlib/fuzzed/zstd.test.ts` | 1/29 |  |
| `TIMEOUT` | `test/js/node/zlib/zip.test.ts` | 0/254 |  |
| `TIMEOUT` | `test/js/node/zlib/zlib-handle-bounds-check.test.ts` | 25/0 |  |
| `TIMEOUT` | `test/js/node/zlib/zlib.test.js` | 187/30 |  |
| `TIMEOUT` | `test/js/sql/postgres-connection.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/sql/sql-handles.test.ts` | 111/0 |  |
| `TIMEOUT` | `test/js/sql/sql-mysql-connection.test.ts` | 2/10 |  |
| `TIMEOUT` | `test/js/sql/sql-mysql.auth.test.ts` | 3/10 |  |
| `TIMEOUT` | `test/js/sql/sql-pool.test.ts` | 24/24 |  |
| `TIMEOUT` | `test/js/valkey/reliability/connection-failures.test.ts` | 23/16 |  |
| `TIMEOUT` | `test/js/valkey/reliability/protocol-handling.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/valkey/reliability/resp-nesting-depth.test.ts` | 12/7 |  |
| `TIMEOUT` | `test/js/web/abort/abort.test.ts` | 16/5 |  |
| `TIMEOUT` | `test/js/web/broadcastchannel/broadcast-channel.test.ts` | 9/1 |  |
| `TIMEOUT` | `test/js/web/encoding/text-decoder.test.js` | 15/0 |  |
| `TIMEOUT` | `test/js/web/encoding/text-encoder.test.js` | 12/0 |  |
| `TIMEOUT` | `test/js/web/fetch/body.test.ts` | 467/5 |  |
| `TIMEOUT` | `test/js/web/fetch/client-fetch.test.ts` | 41/3 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-args.test.ts` | 47/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-backpressure.test.ts` | 9/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-gzip.test.ts` | 35/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http2-adversarial.test.ts` | 51/14 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http2-client.test.ts` | 1/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http3-client.test.ts` | 98/24 | `BunSocketContextOptions` ABI `SEGV 0x1` 彻底消除，推进至 L2294+; 剩余 `ML-DSA-87` 属 BoringSSL 版本不支持与 60s 窗口超时 |
| `TIMEOUT` | `test/js/web/fetch/fetch-http3-syscall-fault.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-keepalive.test.ts` | 15/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-leak.test.ts` | 5/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch.stream.test.ts` | 86/1 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch.test.ts` | 7/1 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch.tls.test.ts` | 30/0 |  |
| `TIMEOUT` | `test/js/web/html/FormData.test.ts` | 186/52 |  |
| `TIMEOUT` | `test/js/web/streams/compression.test.ts` | 86/4 |  |
| `TIMEOUT` | `test/js/web/streams/streams.test.js` | 61/3 |  |
| `TIMEOUT` | `test/js/web/timers/setImmediate.test.js` | 3/1 |  |
| `TIMEOUT` | `test/js/web/timers/setTimeout.test.js` | 29/0 |  |
| `TIMEOUT` | `test/js/web/web-globals.test.js` | 0/0 |  |
| `TIMEOUT` | `test/js/web/workers/structured-clone.test.ts` | 169/2 |  |
| `TIMEOUT` | `test/js/web/workers/worker-late-completion.test.ts` | 0/9 |  |
| `TIMEOUT` | `test/js/web/workers/worker-terminate-lifetime.test.ts` | 3/2 |  |
| `TIMEOUT` | `test/js/web/workers/worker.test.ts` | 29/1 |  |
| `TIMEOUT` | `test/js/workerd/html-rewriter.test.js` | 0/0 |  |
| `TIMEOUT` | `test/napi/addon-allocations.test.ts` | 4/0 |  |
| `TIMEOUT` | `test/napi/node-napi-tests/test/node-api/test_callback_scope/do.test.ts` | 0/3 | native addon build timed out at 8s cap |

## 四、v1.5.0 显式冻结分组汇总

| 状态 | 目录 | 文件数 | 原因 |
| :--- | :--- | :---: | :--- |
| `FROZEN_WEBKIT` | `test/aot/` | 1316 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/engine/` | 109 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/runner-suites/` | 35 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/bundler/` | 21 | Bun 1.5 --trim AOT / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/builtins/` | 19 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/cli/` | 17 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/compiler/` | 13 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/perf/` | 13 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/` | 13 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/bundler/` | 10 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/load/` | 9 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/backend-packages/` | 8 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/servers/` | 8 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/build-scaling/` | 7 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/trimmed-is-whole/` | 6 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/frameworks/` | 4 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/loader/` | 4 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/tools/` | 4 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/test/` | 3 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/backend/` | 2 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/internal/` | 2 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/analysis-scaling/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/aot/trimmed-against-whole/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_ENV` | `test/bundler/` | 1 | Integrity check failed for tarball: ip-address |
| `FROZEN_WEBKIT` | `test/bundler/transpiler/` | 1 | Precompiled WebKit/JSC Annex B block function arguments + default params |
| `FROZEN_WEBKIT` | `test/bundler/trim-runtime-icu/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/cli/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/cli/check/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/cli/compile/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_ENV` | `test/cli/create/` | 1 | tarball integrity check failure: @types/node, bun-types, @types/react |
| `FROZEN_WEBKIT` | `test/cli/inspect/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_ENV` | `test/cli/run/` | 1 | TMPDIR inside repo has parent node_modules disabling global_cache=.auto (passes in /tmp) |
| `FROZEN_WEBKIT` | `test/cli/run/` | 1 | Bun 1.5 --aot / WebKit ENABLE(AOT) |
| `FROZEN_WEBKIT` | `test/internal/` | 1 | Bun 1.5 --hardened-malloc / WebKit |
| `FROZEN_WEBKIT` | `test/internal/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/internal/trim/` | 1 | Bun 1.5 --trim / AOT runtime |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | Bun 1.5 --hardened-malloc / WebKit |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | Bun 1.5 Promise.allKeyed / WebKit useAwaitDictionary |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | prebuilt WebKit 5488984d endOfMainThreadStack/RegExp stack check under 700KB env |
| `FROZEN_WEBKIT` | `test/js/bun/` | 1 | prebuilt WebKit 5488984d missing jscInternals.jitTierOf |
| `FROZEN_ENV` | `test/js/node/` | 1 | host fs.inotify.max_user_instances=128 exhausted by 8 concurrent watchers |
| `FROZEN_ENV` | `test/js/node/` | 1 | tarball integrity check failure: ip-address |
| `FROZEN_WEBKIT` | `test/js/node/` | 1 | prebuilt WebKit 5488984d Gigacage vs mimalloc dual-allocator OOM window |
| `FROZEN_ENV` | `test/napi/` | 1 | system Node v24.3.0 headers lack node_api_create_object_with_properties |
| `FROZEN_ENV` | `test/napi/` | 1 | tarball integrity check failure: @types/node |
| `FROZEN_ENV` | `test/napi/` | 1 | tarball integrity check failure: @types/node, ip-address, bun-types |
