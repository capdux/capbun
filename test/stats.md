# CP-Bun 多版本测试进度账本（由 `test/stats.db` 自动生成）

> **单一事实源**：`test/stats.db`（WAL SQLite） | **当前活跃版本**：`v1.5.0` | **生成时间**：2026-12-27T16:53:15Z
> 请勿手工编辑本文件；使用 `python3 scripts/stats_db.py run|record|report` 更新。

## 一、版本总览

| 版本 | 上游 Ref | CP Commit | 总文件 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| `1.5.0` | `bun-v1.5.0` | `99632f2ebbc` | 4833 | 2216 | 356 | 1647 | 0 |
| `1.4.5` | `bun-v1.4.5` | `99632f2ebbc` | 2348 | 2342 | 0 | 6 | 0 |

## 二、v1.5.0 目录分布（按失败/待测排序）

| 目录 | 总数 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `test/js/node/` | 441 | 301 | 110 | 3 | 0 |
| `test/js/bun/` | 677 | 510 | 106 | 4 | 0 |
| `test/js/web/` | 199 | 161 | 37 | 0 | 0 |
| `test/cli/install/` | 115 | 73 | 36 | 0 | 0 |
| `test/bundler/` | 112 | 31 | 11 | 32 | 0 |
| `test/bundler/transpiler/` | 28 | 16 | 10 | 0 | 0 |
| `test/js/sql/` | 90 | 82 | 7 | 0 | 0 |
| `test/cli/test/` | 25 | 16 | 6 | 3 | 0 |
| `test/cli/run/` | 46 | 37 | 5 | 2 | 0 |
| `test/js/valkey/` | 15 | 9 | 5 | 0 | 0 |
| `test/bake/` | 6 | 2 | 3 | 0 | 0 |
| `test/internal/` | 57 | 19 | 3 | 4 | 0 |
| `test/cli/hot/` | 4 | 2 | 2 | 0 | 0 |
| `test/cli/watch/` | 3 | 1 | 2 | 0 | 0 |
| `test/js/workerd/` | 3 | 1 | 2 | 0 | 0 |
| `test/cli/` | 23 | 7 | 1 | 14 | 0 |
| `test/cli/compile/` | 5 | 0 | 1 | 1 | 0 |
| `test/cli/init/` | 1 | 0 | 1 | 0 | 0 |
| `test/cli/inspect/` | 9 | 5 | 1 | 1 | 0 |
| `test/config/bunfig/` | 2 | 1 | 1 | 0 | 0 |
| `test/integration/bun-types/` | 4 | 3 | 1 | 0 | 0 |
| `test/js/first_party/` | 24 | 13 | 1 | 0 | 0 |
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
| `FAIL` | `test/bundler/bun-build-dts.test.ts` | 22/68 |  |
| `FAIL` | `test/bundler/bundler_files.test.ts` | 33/16 |  |
| `FAIL` | `test/bundler/bundler_string.test.ts` | 66/3 | missing:filenamify |
| `FAIL` | `test/bundler/cli.test.ts` | 57/78 |  |
| `FAIL` | `test/bundler/compile-asset-bunfs.test.ts` | 1/11 |  |
| `FAIL` | `test/bundler/compile-corrupted-embed.test.ts` | 0/5 |  |
| `FAIL` | `test/bundler/compile-embedded-root-is-a-read-only-folder.test.ts` | 0/2 |  |
| `FAIL` | `test/bundler/compile-interrupted.test.ts` | 2/5 |  |
| `FAIL` | `test/bundler/html-import-manifest.test.ts` | 13/2 | missing:source-map |
| `FAIL` | `test/bundler/metafile.test.ts` | 62/24 |  |
| `FAIL` | `test/bundler/transpiler/es-decorators.test.ts` | 60/413 |  |
| `FAIL` | `test/bundler/transpiler/jsx-tsconfig-react-jsx.test.ts` | 10/31 |  |
| `FAIL` | `test/bundler/transpiler/language.test.ts` | 33/101 |  |
| `FAIL` | `test/bundler/transpiler/preserve-use-strict-cjs.test.ts` | 4/10 |  |
| `FAIL` | `test/bundler/transpiler/runtime-transpiler.test.ts` | 22/1 |  |
| `FAIL` | `test/bundler/transpiler/template-literal.test.ts` | 1/9 |  |
| `FAIL` | `test/bundler/transpiler/transpiler.test.js` | 0/0 |  |
| `FAIL` | `test/bundler/transpiler/ts-use-define-for-class-fields.test.ts` | 20/14 |  |
| `FAIL` | `test/cli/bun.test.ts` | 162/139 |  |
| `FAIL` | `test/cli/inspect/compile-bytecode-tooling.test.ts` | 3/2 |  |
| `FAIL` | `test/cli/install/bun-add.test.ts` | 139/85 |  |
| `FAIL` | `test/cli/install/bun-audit.test.ts` | 19/241 |  |
| `FAIL` | `test/cli/install/bun-install-env-file.test.ts` | 8/38 |  |
| `FAIL` | `test/cli/install/bun-install-link-path.test.ts` | 8/43 |  |
| `FAIL` | `test/cli/install/bun-install-native-binlink.test.ts` | 22/9 |  |
| `FAIL` | `test/cli/install/bun-install-package-extensions.test.ts` | 10/37 |  |
| `FAIL` | `test/cli/install/bun-install-patch.test.ts` | 27/26 |  |
| `FAIL` | `test/cli/install/bun-install-without-fd-paths.test.ts` | 1/14 |  |
| `FAIL` | `test/cli/install/bun-link.test.ts` | 31/31 |  |
| `FAIL` | `test/cli/install/bun-lockb.test.ts` | 23/53 |  |
| `FAIL` | `test/cli/install/bun-pm-cache-pack.test.ts` | 0/207 |  |
| `FAIL` | `test/cli/install/bun-pm-pkg.test.ts` | 77/61 |  |
| `FAIL` | `test/cli/install/bun-pm.test.ts` | 44/150 |  |
| `FAIL` | `test/cli/install/bun-publish.test.ts` | 65/221 |  |
| `FAIL` | `test/cli/install/bun-update-lockfile-sync.test.ts` | 34/144 |  |
| `FAIL` | `test/cli/install/bun-update-transitive.test.ts` | 55/271 |  |
| `FAIL` | `test/cli/install/bunx.test.ts` | 72/177 |  |
| `FAIL` | `test/cli/install/config-precedence.test.ts` | 75/74 |  |
| `FAIL` | `test/cli/install/migration/migrate.test.ts` | 0/0 |  |
| `FAIL` | `test/cli/install/migration/pnpm-lock-v9.test.ts` | 24/145 |  |
| `FAIL` | `test/cli/install/migration/yarn-berry.test.ts` | 0/117 |  |
| `FAIL` | `test/cli/install/migration/yarn-lock-migration.test.ts` | 6/67 |  |
| `FAIL` | `test/cli/install/nested-overrides.test.ts` | 74/244 |  |
| `FAIL` | `test/cli/run/transpiler-cache.test.ts` | 27/10 |  |
| `FAIL` | `test/cli/test/coverage.test.ts` | 0/0 |  |
| `FAIL` | `test/cli/test/test-environment.test.ts` | 1/147 |  |
| `FAIL` | `test/internal/builtin-parser.test.ts` | 34/34 |  |
| `FAIL` | `test/internal/export-lists-of-both-texts-of-modules.test.ts` | 0/3 |  |
| `FAIL` | `test/js/bun/archive-golden/archive-golden.test.ts` | 27/25 |  |
| `FAIL` | `test/js/bun/archive.test.ts` | 141/72 |  |
| `FAIL` | `test/js/bun/bun-object/deep-equals.test.ts` | 136/142 |  |
| `FAIL` | `test/js/bun/compile/jit-policy.test.ts` | 0/6 |  |
| `FAIL` | `test/js/bun/css/color.test.ts` | 1077/77 |  |
| `FAIL` | `test/js/bun/css/css.test.ts` | 79/37 |  |
| `FAIL` | `test/js/bun/dns/dns-interleave.test.ts` | 0/1 |  |
| `FAIL` | `test/js/bun/ffi/cc.test.ts` | 15/35 |  |
| `FAIL` | `test/js/bun/ffi/ffi.test.js` | 0/0 |  |
| `FAIL` | `test/js/bun/globals.test.js` | 20/4 |  |
| `FAIL` | `test/js/bun/http/bun-serve-headers.test.ts` | 24/33 |  |
| `FAIL` | `test/js/bun/http/bun-serve-html-hot-reload-drop.test.ts` | 0/3 |  |
| `FAIL` | `test/js/bun/http/bun-serve-html.test.ts` | 31/82 |  |
| `FAIL` | `test/js/bun/http/bun-serve-routes.test.ts` | 70/22 |  |
| `FAIL` | `test/js/bun/http/serve-epoll-add-fail.test.ts` | 7/1 |  |
| `FAIL` | `test/js/bun/http/serve-http3.test.ts` | 0/0 | `us_socket_group_deinit` C 断言彻底消除，推进至 L3251+ |
| `FAIL` | `test/js/bun/image/image.test.ts` | 133/12 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-blocks.test.ts` | 76/33 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-rules-many.test.ts` | 17/7 |  |
| `FAIL` | `test/js/bun/image/jpeg-golden/jpeg-rules-progressive.test.ts` | 37/3 |  |
| `FAIL` | `test/js/bun/image/png-golden/png-rules-image.test.ts` | 25/4 |  |
| `FAIL` | `test/js/bun/image/webp-golden/webp-golden.test.ts` | 2/5 |  |
| `FAIL` | `test/js/bun/image/webp-golden/webp-rules.test.ts` | 64/4 |  |
| `FAIL` | `test/js/bun/import-attributes/import-attributes.test.ts` | 19/58 |  |
| `FAIL` | `test/js/bun/jsc-stress/fixtures/simd-baseline.test.ts` | 112/56 |  |
| `FAIL` | `test/js/bun/jsc/bun-jsc.test.ts` | 57/25 |  |
| `FAIL` | `test/js/bun/jsc/polymorphic-loads-of-constants.test.ts` | 4/12 |  |
| `FAIL` | `test/js/bun/jsc/webkit-upgrade-2a7d2c3b26.test.ts` | 9/6 |  |
| `FAIL` | `test/js/bun/jsonl/jsonl-parse.test.ts` | 297/20 |  |
| `FAIL` | `test/js/bun/net/socket-syscall-fault.test.ts` | 4/10 |  |
| `FAIL` | `test/js/bun/net/tls-close-notify-backpressure.test.ts` | 6/9 |  |
| `FAIL` | `test/js/bun/net/tls-reject-before-client-cert.test.ts` | 64/64 |  |
| `FAIL` | `test/js/bun/perf_hooks/histogram.test.ts` | 57/41 |  |
| `FAIL` | `test/js/bun/resolve/build-error.test.ts` | 9/10 |  |
| `FAIL` | `test/js/bun/resolve/commonjs-file-runs-once.test.ts` | 26/22 |  |
| `FAIL` | `test/js/bun/resolve/commonjs-import-order.test.ts` | 58/121 |  |
| `FAIL` | `test/js/bun/resolve/import-of-a-file-url-with-a-query.test.ts` | 10/20 |  |
| `FAIL` | `test/js/bun/resolve/import-of-a-module-being-evaluated.test.ts` | 5/12 |  |
| `FAIL` | `test/js/bun/resolve/query-with-a-slash.test.ts` | 2/19 |  |
| `FAIL` | `test/js/bun/resolve/require-esm-while-loading.test.ts` | 8/13 |  |
| `FAIL` | `test/js/bun/resolve/resolve-error.test.ts` | 37/6 |  |
| `FAIL` | `test/js/bun/s3/s3-list-encode-overflow.test.ts` | 37/25 |  |
| `FAIL` | `test/js/bun/s3/s3.test.ts` | 442/21 |  |
| `FAIL` | `test/js/bun/spawn/spawn-cgroup.test.ts` | 0/0 |  |
| `FAIL` | `test/js/bun/spawn/spawn.test.ts` | 0/0 |  |
| `FAIL` | `test/js/bun/test/expect-extend.test.js` | 31/91 |  |
| `FAIL` | `test/js/bun/test/expect.test.js` | 431/46 |  |
| `FAIL` | `test/js/bun/test/import-meta-env.test.ts` | 0/211 |  |
| `FAIL` | `test/js/bun/test/jest-each.test.ts` | 25/10 |  |
| `FAIL` | `test/js/bun/test/mock-fn.test.js` | 509/335 | 4 类断言崩溃全消除 -> **509 pass / 335 fail**, 39,142 expect( |
| `FAIL` | `test/js/bun/test/mock/macros-beside-tests.test.ts` | 2/2 |  |
| `FAIL` | `test/js/bun/test/mock/mock-hoist.test.ts` | 41/93 |  |
| `FAIL` | `test/js/bun/toml/toml.test.ts` | 63/47 |  |
| `FAIL` | `test/js/bun/transpiler/repl-transform.test.ts` | 55/19 |  |
| `FAIL` | `test/js/bun/typescript/type-export.test.ts` | 78/4 |  |
| `FAIL` | `test/js/bun/util/inspect-error.test.js` | 49/3 |  |
| `FAIL` | `test/js/bun/util/uncaught-error-trace.test.ts` | 11/26 |  |
| `FAIL` | `test/js/bun/util/zstd-golden/zstd-golden-mixed.test.ts` | 0/16 |  |
| `FAIL` | `test/js/bun/util/zstd-golden/zstd-golden.test.ts` | 2/8 |  |
| `FAIL` | `test/js/bun/util/zstd.test.ts` | 78/274 |  |
| `FAIL` | `test/js/bun/webview/webview-chrome.test.ts` | 9/51 |  |
| `FAIL` | `test/js/first_party/undici/undici.test.ts` | 21/57 |  |
| `FAIL` | `test/js/node/assert/deep-equal.test.ts` | 384/118 | UBSan 崩溃消除 -> **384 pass / 118 fail**, +22 pass, 767 expect( |
| `FAIL` | `test/js/node/async_hooks/AsyncLocalStorage.test.ts` | 68/30 |  |
| `FAIL` | `test/js/node/crypto/crypto-rsa.test.js` | 29/16 |  |
| `FAIL` | `test/js/node/crypto/crypto.key-objects.test.ts` | 90/16 |  |
| `FAIL` | `test/js/node/crypto/crypto.test.ts` | 410/57 |  |
| `FAIL` | `test/js/node/crypto/x509.test.ts` | 37/25 |  |
| `FAIL` | `test/js/node/dns/dns-lookup-keepalive.test.ts` | 9/15 |  |
| `FAIL` | `test/js/node/fs/cp.test.ts` | 48/1 |  |
| `FAIL` | `test/js/node/fs/fs-stat-seccomp-linux.test.ts` | 22/6 |  |
| `FAIL` | `test/js/node/fs/fs.test.ts` | 641/19 |  |
| `FAIL` | `test/js/node/http/node-fetch.test.js` | 62/26 |  |
| `FAIL` | `test/js/node/http/node-http-accessors-added-between-a-socket-and-their-owner.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/http/node-http-accessors-added-under-names-that-a-response-stores.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-agent-free-socket.test.ts` | 1/12 |  |
| `FAIL` | `test/js/node/http/node-http-incoming-message-own-keys.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-net-socket-replaced.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/http/node-http-own-accessors-on-an-exchange.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/http/node-http-own-keys-through-an-exchange.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-receivers-that-are-no-messages.test.ts` | 0/3 |  |
| `FAIL` | `test/js/node/http/node-http-replaced-accessors-of-a-socket.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/http/node-http-server-uses-the-members-of-its-socket.test.ts` | 3/1 |  |
| `FAIL` | `test/js/node/http/node-http-state-through-an-heir-and-a-proxy.test.ts` | 0/2 |  |
| `FAIL` | `test/js/node/http/node-http-what-a-changed-member-throws-while-a-request-ends.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/inspector/inspector.test.ts` | 13/14 |  |
| `FAIL` | `test/js/node/late-modules-read-by-name.test.ts` | 0/1 |  |
| `FAIL` | `test/js/node/members-of-prototype-objects-for-any-receiver.test.ts` | 5/27 |  |
| `FAIL` | `test/js/node/module/node-module-module.test.js` | 51/39 |  |
| `FAIL` | `test/js/node/module/require-extensions.test.ts` | 11/17 |  |
| `FAIL` | `test/js/node/module/sync-builtin-esm-exports.test.ts` | 2/35 |  |
| `FAIL` | `test/js/node/perf_hooks/perf_hooks.test.ts` | 18/8 |  |
| `FAIL` | `test/js/node/process/process-exit-hook.test.ts` | 0/9 |  |
| `FAIL` | `test/js/node/process/process-nexttick-is-native-code.test.ts` | 9/2 |  |
| `FAIL` | `test/js/node/process/process-stdio.test.ts` | 52/4 |  |
| `FAIL` | `test/js/node/quic/quic-sni.test.ts` | 13/19 |  |
| `FAIL` | `test/js/node/sqlite/node-sqlite.test.ts` | 0/0 |  |
| `FAIL` | `test/js/node/stream/node-stream-reads-and-messages.test.ts` | 1/2 |  |
| `FAIL` | `test/js/node/stream/node-stream.test.js` | 0/1 |  |
| `FAIL` | `test/js/node/tls/node-tls-cert.test.ts` | 80/14 |  |
| `FAIL` | `test/js/node/tls/node-tls-internals.test.ts` | 41/44 |  |
| `FAIL` | `test/js/node/tls/ssl-ctx-cache.test.ts` | 30/12 |  |
| `FAIL` | `test/js/node/tls/test-use-system-ca.test.ts` | 43/29 |  |
| `FAIL` | `test/js/node/tty.test.ts` | 60/49 |  |
| `FAIL` | `test/js/node/v8/capture-stack-trace.test.js` | 0/0 |  |
| `FAIL` | `test/js/node/visible-surface.test.ts` | 0/3 |  |
| `FAIL` | `test/js/node/vm/vm-proxy-in-global-prototype.test.ts` | 13/2 | prebuilt WebKit 5488984d forbids Proxy in global prototype chain |
| `FAIL` | `test/js/node/zlib/brotli.test.ts` | 167/349 |  |
| `FAIL` | `test/js/node/zlib/fuzzed/brotli.test.ts` | 1/48 |  |
| `FAIL` | `test/js/node/zlib/fuzzed/deflate.test.ts` | 1/48 |  |
| `FAIL` | `test/js/node/zlib/fuzzed/unzstd.test.ts` | 2/47 |  |
| `FAIL` | `test/js/node/zlib/fuzzed/zstd.test.ts` | 1/48 |  |
| `FAIL` | `test/js/node/zlib/zip.test.ts` | 0/259 |  |
| `FAIL` | `test/js/node/zlib/zlib-golden/zlib-golden-steps.test.ts` | 2/18 |  |
| `FAIL` | `test/js/node/zlib/zlib-golden/zlib-golden-whole.test.ts` | 2/20 |  |
| `FAIL` | `test/js/node/zlib/zlib-handle-bounds-check.test.ts` | 95/39 |  |
| `FAIL` | `test/js/node/zlib/zlib.test.js` | 653/62 |  |
| `FAIL` | `test/js/sql/sql-handles.test.ts` | 262/4 |  |
| `FAIL` | `test/js/sql/sql-options.test.ts` | 141/77 |  |
| `FAIL` | `test/js/valkey/reliability/error-handling.test.ts` | 150/125 |  |
| `FAIL` | `test/js/valkey/valkey-tls-verify.test.ts` | 19/25 |  |
| `FAIL` | `test/js/web/encoding/text-decoder.test.js` | 141/13 |  |
| `FAIL` | `test/js/web/fetch/body.test.ts` | 843/61 |  |
| `FAIL` | `test/js/web/fetch/fetch-abort-stream-body.test.ts` | 84/15 |  |
| `FAIL` | `test/js/web/fetch/fetch-args.test.ts` | 119/13 |  |
| `FAIL` | `test/js/web/fetch/fetch-http3-syscall-fault.test.ts` | 0/2 |  |
| `FAIL` | `test/js/web/fetch/fetch-preconnect.test.ts` | 21/1 |  |
| `FAIL` | `test/js/web/fetch/fetch.tls.test.ts` | 52/16 |  |
| `FAIL` | `test/js/web/fetch/fetch.tls.wildcard.test.ts` | 204/43 |  |
| `FAIL` | `test/js/web/fetch/headers.test.ts` | 149/19 | SEGV 彻底消除 -> 143 pass / 25 fail, 2,189 expect( |
| `FAIL` | `test/js/web/html/FormData-multipart-serialization.test.ts` | 5/1 |  |
| `FAIL` | `test/js/web/html/FormData.test.ts` | 192/86 |  |
| `FAIL` | `test/js/workerd/html-rewriter.test.js` | 0/0 |  |
| `FAIL` | `test/napi/node-napi-tests/test/node-api/test_callback_scope/do.test.ts` | 0/3 | native addon build timed out at 8s cap |
| `FAIL` | `test/regression/issue/cyclic-imports-async-bundler.test.js` | 0/1 |  |
| `FAIL` | `test/v8/v8.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/bake/app-options.test.ts` | 3/2 |  |
| `TIMEOUT` | `test/bake/deinitialization.test.ts` | 6/4 |  |
| `TIMEOUT` | `test/bake/serve-plugins-dev-server.test.ts` | 4/3 |  |
| `TIMEOUT` | `test/bundler/transpiler/decorators.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/bundler/transpiler/macro-test.test.ts` | 24/10 |  |
| `TIMEOUT` | `test/cli/compile/compile.test.ts` | 3/109 |  |
| `TIMEOUT` | `test/cli/hot/hot.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/hot/installed-package.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/init/init.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/cli/install/bun-install-git-deps.test.ts` | 6/197 |  |
| `TIMEOUT` | `test/cli/install/bun-install-lifecycle-scripts.test.ts` | 64/174 |  |
| `TIMEOUT` | `test/cli/install/bun-install-registry.test.ts` | 92/77 |  |
| `TIMEOUT` | `test/cli/install/bun-install-retry.test.ts` | 6/3 |  |
| `TIMEOUT` | `test/cli/install/bun-install-security-provider.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/install/bun-install-streaming-extract.test.ts` | 20/34 |  |
| `TIMEOUT` | `test/cli/install/bun-install.test.ts` | 291/306 |  |
| `TIMEOUT` | `test/cli/install/bun-pack.test.ts` | 36/59 |  |
| `TIMEOUT` | `test/cli/install/bun-pm-diff.test.ts` | 2/16 |  |
| `TIMEOUT` | `test/cli/install/bun-workspaces.test.ts` | 91/130 |  |
| `TIMEOUT` | `test/cli/install/npmrc.test.ts` | 229/207 |  |
| `TIMEOUT` | `test/cli/install/symlink-path-traversal.test.ts` | 6/12 |  |
| `TIMEOUT` | `test/cli/install/tarball-golden/bun-install-tarball-golden.test.ts` | 1/2 |  |
| `TIMEOUT` | `test/cli/run/filter-workspace.test.ts` | 54/2 |  |
| `TIMEOUT` | `test/cli/run/preload-test.test.js` | 8/5 |  |
| `TIMEOUT` | `test/cli/run/require-cache.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/run/run-crash-handler.test.ts` | 2/6 |  |
| `TIMEOUT` | `test/cli/test/bun-test.test.ts` | 89/7 |  |
| `TIMEOUT` | `test/cli/test/isolation-one-module-fetched-twice.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/test/isolation.test.ts` | 37/26 |  |
| `TIMEOUT` | `test/cli/test/parallel.test.ts` | 34/11 |  |
| `TIMEOUT` | `test/cli/watch/restart-after-crash.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/cli/watch/watch.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/config/bunfig/bunfig-errors.test.ts` | 17/6 |  |
| `TIMEOUT` | `test/integration/bun-types/bun-types.test.ts` | 19/2 |  |
| `TIMEOUT` | `test/internal/build-cli-config-flags.test.ts` | 0/9 |  |
| `TIMEOUT` | `test/js/bun/archive-zip/archive-zip.test.ts` | 63/767 |  |
| `TIMEOUT` | `test/js/bun/cron/in-process-cron.test.ts` | 18/0 |  |
| `TIMEOUT` | `test/js/bun/css/css-loader.test.ts` | 4/18 |  |
| `TIMEOUT` | `test/js/bun/gc/gc-controller-cadence.test.ts` | 6/6 |  |
| `TIMEOUT` | `test/js/bun/glob/match.test.ts` | 502/10 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-args.test.ts` | 88/19 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-file.test.ts` | 175/13 |  |
| `TIMEOUT` | `test/js/bun/http/bun-serve-html-build-holds-server.test.ts` | 4/3 |  |
| `TIMEOUT` | `test/js/bun/http/bun-server.test.ts` | 62/12 |  |
| `TIMEOUT` | `test/js/bun/http/fetch-file-upload.test.ts` | 10/3 |  |
| `TIMEOUT` | `test/js/bun/http/node-http-pipeline-callbacks.test.ts` | 10/46 |  |
| `TIMEOUT` | `test/js/bun/http/request-smuggling.test.ts` | 98/9 |  |
| `TIMEOUT` | `test/js/bun/http/serve-body-leak.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/http/serve-direct-readable-stream.test.ts` | 72/8 |  |
| `TIMEOUT` | `test/js/bun/http/serve-http2-lifecycle.test.ts` | 2/8 |  |
| `TIMEOUT` | `test/js/bun/http/serve-pending-promise-abort-leak.test.ts` | 17/6 |  |
| `TIMEOUT` | `test/js/bun/http/serve-reused-response.test.ts` | 11/9 |  |
| `TIMEOUT` | `test/js/bun/image/image-adversarial.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/io/bun-write.test.js` | 59/23 |  |
| `TIMEOUT` | `test/js/bun/jsc-stress/jsc-stress.test.ts` | 99/6 |  |
| `TIMEOUT` | `test/js/bun/jsc/heapStats-mimalloc.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/md/md-edge-cases.test.ts` | 47/6 |  |
| `TIMEOUT` | `test/js/bun/repl/repl.test.ts` | 66/8 |  |
| `TIMEOUT` | `test/js/bun/resolve/import-below-a-refused-require.test.ts` | 0/5 |  |
| `TIMEOUT` | `test/js/bun/resolve/import-defer.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/s3/s3-connection-close.test.ts` | 4/4 |  |
| `TIMEOUT` | `test/js/bun/s3/s3-upload-abort.test.ts` | 7/1 |  |
| `TIMEOUT` | `test/js/bun/shell/bunshell.test.ts` | 93/15 |  |
| `TIMEOUT` | `test/js/bun/shell/shelloutput.test.ts` | 3/0 | wall_timeout after 3 passing tests |
| `TIMEOUT` | `test/js/bun/spawn/spawn-maxbuf.test.ts` | 8/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-pipe-leak.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-pipe-start-error.test.ts` | 10/3 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-stdin-readable-stream.test.ts` | 30/2 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn-stdio-syscall-error.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawn.ipc.test.ts` | 54/14 |  |
| `TIMEOUT` | `test/js/bun/spawn/spawnSync.test.ts` | 16/0 | 14/14 pass before 4-8 GiB Buffer length limit test (timeout=120s) |
| `TIMEOUT` | `test/js/bun/sqlite/sqlite.test.js` | 233/3 |  |
| `TIMEOUT` | `test/js/bun/test/bun_test.test.ts` | 6/1 |  |
| `TIMEOUT` | `test/js/bun/test/expect-deferred.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/bun/test/mock/mock-module.test.ts` | 35/163 |  |
| `TIMEOUT` | `test/js/bun/test/printing/diffexample.test.ts` | 5/3 |  |
| `TIMEOUT` | `test/js/bun/test/printing/dom-nodes.test.ts` | 15/64 |  |
| `TIMEOUT` | `test/js/bun/util/bun-file-fd-read.test.ts` | 5/1 |  |
| `TIMEOUT` | `test/js/bun/websocket/websocket-server-upgrade-early-frames.test.ts` | 11/3 |  |
| `TIMEOUT` | `test/js/bun/webview/webview-chrome-pipe.test.ts` | 9/5 |  |
| `TIMEOUT` | `test/js/node/child_process/child-process-stdio.test.js` | 9/5 |  |
| `TIMEOUT` | `test/js/node/child_process/child_process.test.ts` | 8/16 |  |
| `TIMEOUT` | `test/js/node/child_process/child_process_ipc_handle.test.ts` | 29/2 |  |
| `TIMEOUT` | `test/js/node/cluster.test.ts` | 10/17 |  |
| `TIMEOUT` | `test/js/node/dgram/node-dgram.test.js` | 7/1 |  |
| `TIMEOUT` | `test/js/node/diagnostics_channel/diagnostics_channel.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/disallow-code-generation-from-strings.test.ts` | 1/14 |  |
| `TIMEOUT` | `test/js/node/fs/fs-oom.test.ts` | 11/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-backpressure.test.ts` | 46/13 |  |
| `TIMEOUT` | `test/js/node/http/node-http-closed-response.test.ts` | 0/6 |  |
| `TIMEOUT` | `test/js/node/http/node-http-connect.test.ts` | 7/21 |  |
| `TIMEOUT` | `test/js/node/http/node-http-displaced-response.test.ts` | 6/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-fast-path-regressions.test.ts` | 0/30 |  |
| `TIMEOUT` | `test/js/node/http/node-http-header-value-sends-another-response.test.ts` | 1/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-maxHeadersCount.test.ts` | 67/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-parser.test.ts` | 103/56 | wall_timeout after passing tests through ConnectionsList |
| `TIMEOUT` | `test/js/node/http/node-http-proxy-traps.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-req-socket-pause.test.ts` | 4/4 |  |
| `TIMEOUT` | `test/js/node/http/node-http-request-end-reads-its-socket.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-reset-behind-end.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-abort-events.test.ts` | 98/30 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-close-drain.test.ts` | 6/2 |  |
| `TIMEOUT` | `test/js/node/http/node-http-server-socket-end-drain.test.ts` | 24/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-timeouts-under-fake-timers.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http/node-http-transfer-encoding.test.ts` | 55/16 |  |
| `TIMEOUT` | `test/js/node/http/node-http-upgrade-body.test.ts` | 15/19 |  |
| `TIMEOUT` | `test/js/node/http/node-https-server.test.ts` | 40/32 |  |
| `TIMEOUT` | `test/js/node/http/probes/node-http-probes.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/http2/h2-conformance.test.ts` | 9/11 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2-client-close.test.ts` | 6/9 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2-reset-behind-end.test.ts` | 9/2 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2-streams-rehash.test.ts` | 5/5 |  |
| `TIMEOUT` | `test/js/node/http2/node-http2.test.js` | 237/43 |  |
| `TIMEOUT` | `test/js/node/module/sourcemap.test.js` | 14/1 |  |
| `TIMEOUT` | `test/js/node/net/node-net-reset-behind-end.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/net/node-net-server.test.ts` | 3/3 |  |
| `TIMEOUT` | `test/js/node/net/node-net.test.ts` | 59/6 | wall_timeout after passing tests through #13126 |
| `TIMEOUT` | `test/js/node/process/process-stdin.test.ts` | 15/10 |  |
| `TIMEOUT` | `test/js/node/process/unsettled-top-level-await.test.ts` | 0/1 |  |
| `TIMEOUT` | `test/js/node/quic/quic-endpoint.test.ts` | 0/8 |  |
| `TIMEOUT` | `test/js/node/quic/quic-stream.test.ts` | 9/22 |  |
| `TIMEOUT` | `test/js/node/timers/node-timers.test.ts` | 18/1 |  |
| `TIMEOUT` | `test/js/node/tls/default-ca-native-clients.test.ts` | 1/4 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-context.test.ts` | 60/48 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-duplex-end-verify.test.ts` | 45/44 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-server.test.ts` | 23/12 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-upgrade.test.ts` | 26/5 |  |
| `TIMEOUT` | `test/js/node/tls/node-tls-wrapped-socket-close.test.ts` | 3/14 |  |
| `TIMEOUT` | `test/js/node/tls/renegotiation.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/node/vm/vm.test.ts` | 255/56 |  |
| `TIMEOUT` | `test/js/node/watch/fs.watch.test.ts` | 29/18 |  |
| `TIMEOUT` | `test/js/node/watch/fs.watchFile.test.ts` | 14/2 |  |
| `TIMEOUT` | `test/js/node/worker_threads/terminate-in-a-message-listener-of-a-worker-that-ends-by-itself.test.ts` | 1/1 |  |
| `TIMEOUT` | `test/js/node/worker_threads/worker_threads.test.ts` | 34/39 |  |
| `TIMEOUT` | `test/js/node/zlib/fuzzed/unbrotli.test.ts` | 1/33 |  |
| `TIMEOUT` | `test/js/sql/postgres-connection.test.ts` | 0/0 |  |
| `TIMEOUT` | `test/js/sql/postgres-invalid-message-length.test.ts` | 8/1 |  |
| `TIMEOUT` | `test/js/sql/sql-mysql-connection.test.ts` | 1/5 |  |
| `TIMEOUT` | `test/js/sql/sql-mysql.auth.test.ts` | 3/10 |  |
| `TIMEOUT` | `test/js/sql/sql-pool.test.ts` | 16/21 |  |
| `TIMEOUT` | `test/js/valkey/reliability/connection-failures.test.ts` | 5/10 |  |
| `TIMEOUT` | `test/js/valkey/reliability/protocol-handling.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/valkey/reliability/resp-nesting-depth.test.ts` | 12/5 |  |
| `TIMEOUT` | `test/js/web/abort/abort.test.ts` | 16/2 |  |
| `TIMEOUT` | `test/js/web/broadcastchannel/broadcast-channel.test.ts` | 12/2 |  |
| `TIMEOUT` | `test/js/web/encoding/text-encoder.test.js` | 58/1 |  |
| `TIMEOUT` | `test/js/web/fetch/abort-signal-leak.test.ts` | 3/1 |  |
| `TIMEOUT` | `test/js/web/fetch/blob-oom.test.ts` | 18/0 |  |
| `TIMEOUT` | `test/js/web/fetch/client-fetch.test.ts` | 37/2 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-backpressure.test.ts` | 31/2 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-gzip.test.ts` | 66/8 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http2-adversarial.test.ts` | 8/2 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http2-client.test.ts` | 0/3 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-http3-client.test.ts` | 94/14 | `BunSocketContextOptions` ABI `SEGV 0x1` 彻底消除，推进至 L2294+; 剩余 `ML-DSA-87` 属 BoringSSL 版本不支持与 60s 窗口超时 |
| `TIMEOUT` | `test/js/web/fetch/fetch-keepalive.test.ts` | 74/32 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch-leak.test.ts` | 10/0 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch.stream.test.ts` | 63/1 |  |
| `TIMEOUT` | `test/js/web/fetch/fetch.test.ts` | 384/13 |  |
| `TIMEOUT` | `test/js/web/streams/compression.test.ts` | 8/0 |  |
| `TIMEOUT` | `test/js/web/streams/streams.test.js` | 90/10 |  |
| `TIMEOUT` | `test/js/web/timers/setImmediate.test.js` | 3/1 |  |
| `TIMEOUT` | `test/js/web/timers/setTimeout.test.js` | 29/0 |  |
| `TIMEOUT` | `test/js/web/web-globals.test.js` | 0/0 |  |
| `TIMEOUT` | `test/js/web/websocket/websocket-client-short-read.test.ts` | 12/1 |  |
| `TIMEOUT` | `test/js/web/websocket/websocket.test.js` | 2/0 |  |
| `TIMEOUT` | `test/js/web/workers/structured-clone.test.ts` | 387/3 |  |
| `TIMEOUT` | `test/js/web/workers/worker-late-completion.test.ts` | 0/2 |  |
| `TIMEOUT` | `test/js/web/workers/worker-terminate-lifetime.test.ts` | 4/2 |  |
| `TIMEOUT` | `test/js/web/workers/worker.test.ts` | 26/3 |  |
| `TIMEOUT` | `test/js/workerd/html-rewriter-leak.test.ts` | 7/8 |  |
| `TIMEOUT` | `test/napi/addon-allocations.test.ts` | 32/8 |  |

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
