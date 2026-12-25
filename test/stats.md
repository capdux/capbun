# CP-Bun 多版本测试进度账本（由 `test/stats.db` 自动生成）

> **单一事实源**：`test/stats.db`（WAL SQLite） | **当前活跃版本**：`v1.5.0` | **生成时间**：2026-12-25T03:39:48Z
> 请勿手工编辑本文件；使用 `python3 scripts/stats_db.py run|record|report` 更新。

## 一、版本总览

| 版本 | 上游 Ref | CP Commit | 总文件 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |
| `1.5.0` | `bun-v1.5.0` | `99632f2ebbc` | 4833 | 1448 | 0 | 0 | 3385 |
| `1.4.5` | `bun-v1.4.5` | `99632f2ebbc` | 2348 | 2342 | 0 | 6 | 0 |

## 二、v1.5.0 目录分布（按失败/待测排序）

| 目录 | 总数 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `test/aot/` | 1487 | 0 | 0 | 0 | 1487 |
| `test/js/bun/` | 677 | 282 | 0 | 0 | 395 |
| `test/cli/check/` | 281 | 8 | 0 | 0 | 273 |
| `test/js/node/` | 441 | 186 | 0 | 0 | 255 |
| `test/js/web/` | 199 | 88 | 0 | 0 | 111 |
| `test/aot/engine/` | 109 | 0 | 0 | 0 | 109 |
| `test/bundler/` | 112 | 18 | 0 | 0 | 94 |
| `test/cli/install/` | 115 | 62 | 0 | 0 | 53 |
| `test/regression/issue/` | 431 | 378 | 0 | 0 | 53 |
| `test/internal/` | 57 | 15 | 0 | 0 | 42 |
| `test/aot/runner-suites/` | 35 | 0 | 0 | 0 | 35 |
| `test/internal/builtins-table/` | 33 | 0 | 0 | 0 | 33 |
| `test/internal/source-lints/` | 51 | 19 | 0 | 0 | 32 |
| `test/js/sql/` | 90 | 63 | 0 | 0 | 27 |
| `test/internal/trim/` | 22 | 0 | 0 | 0 | 22 |
| `test/cli/run/` | 46 | 25 | 0 | 0 | 21 |
| `test/aot/builtins/` | 19 | 0 | 0 | 0 | 19 |
| `test/cli/lint/` | 32 | 14 | 0 | 0 | 18 |
| `test/cli/test/` | 25 | 7 | 0 | 0 | 18 |
| `test/aot/cli/` | 17 | 0 | 0 | 0 | 17 |
| `test/cli/` | 23 | 6 | 0 | 0 | 17 |
| `test/bundler/transpiler/` | 28 | 12 | 0 | 0 | 16 |
| `test/bundler/trim-by-use/` | 16 | 0 | 0 | 0 | 16 |
| `test/aot/loader/` | 15 | 0 | 0 | 0 | 15 |
| `test/aot/perf/` | 14 | 0 | 0 | 0 | 14 |
| `test/aot/compiler/` | 13 | 0 | 0 | 0 | 13 |
| `test/bake/dev/` | 21 | 8 | 0 | 0 | 13 |
| `test/bundler/esbuild/` | 13 | 1 | 0 | 0 | 12 |
| `test/aot/resolver/` | 11 | 0 | 0 | 0 | 11 |
| `test/js/first_party/` | 24 | 13 | 0 | 0 | 11 |
| `test/js/third_party/` | 120 | 109 | 0 | 0 | 11 |
| `test/aot/load/` | 9 | 0 | 0 | 0 | 9 |
| `test/js/valkey/` | 15 | 6 | 0 | 0 | 9 |
| `test/aot/backend-packages/` | 8 | 0 | 0 | 0 | 8 |
| `test/aot/servers/` | 8 | 0 | 0 | 0 | 8 |
| `test/aot/build-scaling/` | 7 | 0 | 0 | 0 | 7 |
| `test/cli/format/` | 16 | 9 | 0 | 0 | 7 |
| `test/aot/trimmed-is-whole/` | 6 | 0 | 0 | 0 | 6 |
| `test/cli/compile/` | 5 | 0 | 0 | 0 | 5 |
| `test/cli/inspect/` | 9 | 4 | 0 | 0 | 5 |
| `test/napi/` | 6 | 1 | 0 | 0 | 5 |
| `test/aot/frameworks/` | 4 | 0 | 0 | 0 | 4 |
| `test/aot/tools/` | 4 | 0 | 0 | 0 | 4 |
| `test/bake/` | 6 | 2 | 0 | 0 | 4 |
| `test/bundler/css/` | 9 | 5 | 0 | 0 | 4 |
| `test/cli/hot/` | 4 | 0 | 0 | 0 | 4 |
| `test/packages/s3-server/` | 11 | 7 | 0 | 0 | 4 |
| `test/aot/backend/` | 2 | 0 | 0 | 0 | 2 |
| `test/aot/harness/` | 2 | 0 | 0 | 0 | 2 |
| `test/cli/watch/` | 3 | 1 | 0 | 0 | 2 |
| `test/config/bunfig/` | 2 | 0 | 0 | 0 | 2 |
| `test/integration/bun-types/` | 4 | 2 | 0 | 0 | 2 |
| `test/js/workerd/` | 3 | 1 | 0 | 0 | 2 |
| `test/aot/analysis-scaling/` | 1 | 0 | 0 | 0 | 1 |
| `test/aot/fold/` | 1 | 0 | 0 | 0 | 1 |
| `test/aot/real-apps/` | 1 | 0 | 0 | 0 | 1 |
| `test/aot/trimmed-against-whole/` | 1 | 0 | 0 | 0 | 1 |
| `test/bundler/trim-runtime-icu/` | 1 | 0 | 0 | 0 | 1 |
| `test/cli/bake/` | 1 | 0 | 0 | 0 | 1 |
| `test/cli/create/` | 1 | 0 | 0 | 0 | 1 |
| `test/cli/init/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/datadog-pprof/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/esbuild/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/jsdom/` | 1 | 0 | 0 | 0 | 1 |
| `test/integration/pprof/` | 1 | 0 | 0 | 0 | 1 |
| `test/js/deno/` | 16 | 15 | 0 | 0 | 1 |
| `test/js/junit-reporter/` | 1 | 0 | 0 | 0 | 1 |
| `test/napi/node-napi-tests/` | 55 | 54 | 0 | 0 | 1 |
| `test/regression/` | 2 | 1 | 0 | 0 | 1 |
| `test/v8/` | 1 | 0 | 0 | 0 | 1 |
| `test/` | 1 | 1 | 0 | 0 | 0 |
| `test/bundler/resolver/` | 3 | 3 | 0 | 0 | 0 |
| `test/cli/env/` | 2 | 2 | 0 | 0 | 0 |
| `test/integration/bun-lambda/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/expo-app/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/mysql2/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/nest/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/next-pages/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/sass/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/sharp/` | 1 | 1 | 0 | 0 | 0 |
| `test/integration/svelte/` | 2 | 2 | 0 | 0 | 0 |
| `test/integration/typegraphql/` | 3 | 3 | 0 | 0 | 0 |
| `test/integration/vite-build/` | 1 | 1 | 0 | 0 | 0 |
| `test/packages/registry/` | 4 | 4 | 0 | 0 | 0 |
| `test/snippets/` | 1 | 1 | 0 | 0 | 0 |
